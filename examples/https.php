<?php

/**
 * A web server for HTTPS. Every thread serves many connections at the same time, and keeps them open.
 *
 *     php examples/https.php [certificate.pem key.pem]
 *     curl -ik https://localhost:5557/
 *
 * Needs the extensions sockets, rockets and fhreads. Without arguments it uses the certificate of the tests.
 *
 * All threads watch the same listening socket, each with a poller of its own. A connection stays with the thread that has
 * accepted it, so there is nothing to share and nothing to lock.
 */

const THREADS = 8;
const PORT = 5557;

$ctx = rockets_SSL_CTX_new();
$certificate = $argv[1] ?? __DIR__ . '/../src/tests/certificates/server.crt';
$key = $argv[2] ?? __DIR__ . '/../src/tests/certificates/server.key';
if (rockets_SSL_CTX_use_certificate_file($ctx, $certificate) < 0 || rockets_SSL_CTX_use_PrivateKey_file($ctx, $key) < 0) {
    exit('The certificate cannot be used: ' . rockets_SSL_error() . "\n");
}
rockets_SSL_CTX_set_alpn_protos($ctx, ['http/1.1']);

$listener = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
rockets_setsockopt($listener, SOL_SOCKET, SO_REUSEADDR, 1);
if (rockets_bind($listener, '127.0.0.1', PORT) < 0 || rockets_listen($listener, 1024) < 0) {
    exit('Port ' . PORT . ' cannot be used: ' . socket_strerror(rockets_errno()) . "\n");
}
rockets_set_blocking($listener, false);

final class Connection
{
    public bool $established = false;
    public bool $close = false;
    public string $input = '';
    public string $output = '';

    public function __construct(public readonly int $fd, public readonly int $ssl)
    {
    }

    /** Does what is possible without waiting. Returns what to wait for, or 0 if the connection has ended. */
    public function proceed(): int
    {
        if (!$this->established) {
            if (rockets_SSL_accept($this->ssl) < 0) {
                return $this->wanted();
            }
            $this->established = true;
        }
        do {
            // Read everything: the poller does not know about data that OpenSSL has already taken from the socket.
            while (is_string($data = rockets_SSL_read($this->ssl)) && $data !== '') {
                $this->input .= $data;
            }
            $wanted = $data === '' ? 0 : $this->wanted();
            while (($end = strpos($this->input, "\r\n\r\n")) !== false) {
                $this->output .= $this->respond(substr($this->input, 0, $end));
                $this->input = substr($this->input, $end + 4);
            }
            if ($this->output !== '') {
                $sent = rockets_SSL_write($this->ssl, $this->output);
                if ($sent < strlen($this->output)) {
                    $this->output = substr($this->output, max($sent, 0));
                    return $this->wanted();
                }
                $this->output = '';
            }
        } while ($wanted && rockets_SSL_has_pending($this->ssl));
        return $this->close || strlen($this->input) > 65536 ? 0 : $wanted;
    }

    /** What the last function waits for. */
    private function wanted(): int
    {
        return match (rockets_SSL_get_error($this->ssl)) {
            ROCKETS_SSL_ERROR_WANT_READ => ROCKETS_POLL_IN,
            ROCKETS_SSL_ERROR_WANT_WRITE => ROCKETS_POLL_OUT,
            default => 0,
        };
    }

    /** Requests with a body are not supported. */
    private function respond(string $request): string
    {
        $this->close = $this->close || stripos($request, "\r\nConnection: close") !== false || !str_contains($request, ' HTTP/1.1');
        $body = "rockets\n";
        return "HTTP/1.1 200 OK\r\nServer: rockets\r\nContent-Type: text/plain\r\nContent-Length: " . strlen($body)
            . "\r\nConnection: " . ($this->close ? 'close' : 'keep-alive') . "\r\n\r\n" . $body;
    }

    public function end(): void
    {
        if ($this->established) {
            rockets_SSL_shutdown($this->ssl);
        }
        rockets_SSL_free($this->ssl);
        rockets_close($this->fd);
    }
}

final class HttpsThread extends Thread
{
    public function __construct(private int $listener, private int $ctx)
    {
    }

    public function run(): void
    {
        $poll = rockets_poll_create();
        rockets_poll_set($poll, $this->listener, ROCKETS_POLL_IN);
        $connections = $watched = [];
        while (true) {
            foreach (rockets_poll_wait($poll) as $fd => $events) {
                if ($fd === $this->listener) {
                    // Other threads have been woken up too, so there can be nothing left.
                    while (($new = rockets_accept($fd, false)) >= 0) {
                        rockets_setsockopt($new, SOL_TCP, TCP_NODELAY, 1);
                        $ssl = rockets_SSL_new($this->ctx);
                        rockets_SSL_set_fd($ssl, $new);
                        $connections[$new] = new Connection($new, $ssl);
                        rockets_poll_set($poll, $new, $watched[$new] = ROCKETS_POLL_IN);
                    }
                    continue;
                }
                $wanted = $connections[$fd]->proceed();
                if ($wanted === 0) {
                    $connections[$fd]->end();
                    unset($connections[$fd], $watched[$fd]);
                } elseif ($wanted !== $watched[$fd]) {
                    rockets_poll_set($poll, $fd, $watched[$fd] = $wanted);
                }
            }
        }
    }
}

$threads = [];
for ($i = 0; $i < THREADS; $i++) {
    $threads[$i] = new HttpsThread($listener, $ctx);
    $threads[$i]->start(PTHREADS_INHERIT_ALL);
}
echo 'https://localhost:', PORT, "/\n";
