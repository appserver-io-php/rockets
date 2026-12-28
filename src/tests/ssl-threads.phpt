--TEST--
TLS: several threads share a context, but not a connection
--EXTENSIONS--
sockets
rockets
fhreads
--SKIPIF--
<?php if (!function_exists("rockets_SSL_new")) die("skip built without TLS"); ?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
class Acceptor extends Thread {
    public int $served = 0;
    public function __construct(private int $fd, private int $ctx) {}
    public function run(): void {
        for ($quit = false; !$quit;) {
            $fd = rockets_accept($this->fd);
            $ssl = rockets_SSL_new($this->ctx);
            rockets_SSL_set_fd($ssl, $fd);
            if (rockets_SSL_accept($ssl) === 0) {
                while (($data = rockets_SSL_read($ssl)) !== '' && $data !== -1) {
                    if ($quit = $data === 'quit') break;
                    rockets_SSL_write($ssl, strrev($data));
                    $this->served++;
                }
                rockets_SSL_shutdown($ssl);
            }
            rockets_SSL_free($ssl);
            rockets_close($fd);
        }
    }
}
class Client extends Thread {
    public int $ok = 0;
    public function __construct(private int $port, private int $ctx, private int $number) {}
    public function run(): void {
        for ($i = 0; $i < 25; $i++) {
            $fd = rockets_socket(AF_INET, SOCK_STREAM);
            rockets_connect($fd, '127.0.0.1', $this->port);
            $ssl = rockets_SSL_new($this->ctx);
            rockets_SSL_set_fd($ssl, $fd);
            if (rockets_SSL_connect($ssl, 'localhost') !== 0) die(rockets_SSL_error());
            foreach ($this->number < 0 ? ['quit'] : ["client $this->number", "request $i"] as $data) {
                rockets_SSL_write($ssl, $data);
                $this->ok += rockets_SSL_read($ssl) === strrev($data);
            }
            rockets_SSL_free($ssl);
            rockets_close($fd);
            if ($this->number < 0) break;
        }
    }
}
class Reader extends Thread {
    public mixed $data = null;
    public function __construct(private int $ssl) {}
    public function run(): void { $this->data = rockets_SSL_accept($this->ssl); }
}
[$server, $port] = server();
$sctx = server_ctx();
$cctx = client_ctx();
$threads = [];
for ($i = 0; $i < 4; $i++) $threads[] = new Acceptor($server, $sctx);
for ($i = 0; $i < 4; $i++) $threads[] = new Client($port, $cctx, $i);
foreach ($threads as $thread) $thread->start(PTHREADS_INHERIT_ALL);
for ($i = 4, $ok = 0; $i < 8; $i++) {
    $threads[$i]->join();
    $ok += $threads[$i]->ok;
}
for ($i = 0; $i < 4; $i++) (new Client($port, $cctx, -1))->run();
for ($i = 0, $served = 0; $i < 4; $i++) {
    $threads[$i]->join();
    $served += $threads[$i]->served;
}
var_dump($ok, $served);

// A thread waits for a client, nobody else can use the connection meanwhile.
[$a, $b] = pair();
$ssl = rockets_SSL_new($sctx);
rockets_SSL_set_fd($ssl, $a);
$reader = new Reader($ssl);
$reader->start(PTHREADS_INHERIT_ALL);
for ($i = 0; $i < 2000; $i++) {
    try {
        rockets_SSL_get_error($ssl);
        usleep(1000);
    } catch (Error $e) {
        break;
    }
}
thrown(fn() => rockets_SSL_write($ssl, 'x'));
thrown(fn() => rockets_SSL_free($ssl));
rockets_close($b);
$reader->join();
var_dump($reader->data, rockets_SSL_free($ssl));
?>
--EXPECT--
int(200)
int(200)
Error: The TLS connection is in use by another thread
Error: The TLS connection is in use by another thread
int(-1)
int(0)
