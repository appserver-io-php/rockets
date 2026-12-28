--TEST--
TLS: PHP's own client and server, sessions are resumed
--EXTENSIONS--
sockets
rockets
fhreads
openssl
--SKIPIF--
<?php
if (!function_exists("rockets_SSL_new")) die("skip built without TLS");
if (!class_exists('Openssl\Session')) die('skip needs PHP 8.6');
?>
--FILE--
<?php
require __DIR__ . '/helpers.inc';
class Acceptor extends Thread {
    public function __construct(private int $fd, private int $ctx) {}
    public function run(): void {
        for ($i = 0; $i < 4; $i++) {
            $ssl = rockets_SSL_new($this->ctx);
            rockets_SSL_set_fd($ssl, $fd = rockets_accept($this->fd));
            if (rockets_SSL_accept($ssl) === 0) {
                rockets_SSL_read($ssl);
                rockets_SSL_write($ssl, json_encode(array_diff_key(rockets_SSL_get_info($ssl), ['cipher' => 1, 'group' => 1])));
                rockets_SSL_shutdown($ssl);
            }
            rockets_SSL_free($ssl);
            rockets_close($fd);
        }
    }
}
class StreamServer extends Thread {
    public function __construct(private int $port) {}
    public function run(): void {
        $server = stream_socket_server("tls://127.0.0.1:$this->port", context: stream_context_create(['ssl' =>
            ['local_cert' => CERTIFICATES . 'server.crt', 'local_pk' => CERTIFICATES . 'server.key']]));
        $client = stream_socket_accept($server);
        fwrite($client, strrev(fread($client, 100)));
        fclose($client);
    }
}
$session = null;
function request(int $port, array $options): string {
    global $session;
    $client = stream_socket_client("tls://localhost:$port", $code, $message, 5, STREAM_CLIENT_CONNECT, stream_context_create(['ssl' => $options + [
        'cafile' => CERTIFICATES . 'ca.crt', 'session_new_cb' => function ($stream, $new) use (&$session) { $session = $new; }]]));
    fwrite($client, 'x');
    return stream_get_contents($client);
}
[$server, $port] = server();
$acceptor = new Acceptor($server, server_ctx());
$acceptor->start(PTHREADS_INHERIT_ALL);
foreach ([STREAM_CRYPTO_METHOD_TLSv1_3_CLIENT, STREAM_CRYPTO_METHOD_TLSv1_2_CLIENT] as $method) {
    echo request($port, ['crypto_method' => $method]), "\n";
    echo request($port, ['crypto_method' => $method, 'session_data' => $session]), "\n";
}
$acceptor->join();
rockets_close($server);

$stream = new StreamServer($port);
$stream->start(PTHREADS_INHERIT_ALL);
$fd = rockets_socket(AF_INET, SOCK_STREAM);
for ($i = 0; rockets_connect($fd, '127.0.0.1', $port) !== 0 && $i < 2000; $i++) {
    rockets_close($fd);
    usleep(1000);
    $fd = rockets_socket(AF_INET, SOCK_STREAM);
}
$ssl = rockets_SSL_new(client_ctx());
rockets_SSL_set_fd($ssl, $fd);
var_dump(rockets_SSL_connect($ssl, 'localhost'), rockets_SSL_write($ssl, 'abc'), rockets_SSL_read($ssl));
?>
--EXPECT--
{"version":"TLSv1.3","alpn":"","host":"localhost","resumed":false}
{"version":"TLSv1.3","alpn":"","host":"localhost","resumed":true}
{"version":"TLSv1.2","alpn":"","host":"localhost","resumed":false}
{"version":"TLSv1.2","alpn":"","host":"localhost","resumed":true}
int(0)
int(3)
string(3) "cba"
