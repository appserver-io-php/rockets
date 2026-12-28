--TEST--
TLS: rockets_SSL_sendfile()
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!function_exists("rockets_SSL_new")) die("skip built without TLS"); ?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
$path = __DIR__ . '/ssl-sendfile.tmp';
$data = random_bytes(700000);
file_put_contents($path, $data);
[$server, $client] = tls_pair(server_ctx(), client_ctx());
handshake($server, $client);
foreach ([[0, 0], [5, 10], [100000, 100001], [699999, 5], [700000, 0]] as [$offset, $length]) {
    $expected = substr($data, $offset, $length ?: null);
    $received = '';
    $sent = 0;
    while (strlen($received) < strlen($expected)) {
        if ($sent < strlen($expected)) {
            $n = rockets_SSL_sendfile($server, $path, $offset + $sent, strlen($expected) - $sent);
            if ($n > 0) $sent += $n;
            elseif (!wants($server)) die(rockets_SSL_error());
        }
        while (is_string($part = rockets_SSL_read($client))) $received .= $part;
    }
    var_dump($received === $expected);
}
var_dump(rockets_SSL_sendfile($server, $path, 700000));
var_dump(rockets_SSL_sendfile($server, __DIR__ . '/missing'), rockets_SSL_error());
thrown(fn() => rockets_SSL_sendfile($server, $path, -1));
thrown(fn() => rockets_SSL_sendfile(1, $path));
?>
--CLEAN--
<?php @unlink(__DIR__ . '/ssl-sendfile.tmp'); ?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
int(0)
int(-1)
string(25) "No such file or directory"
ValueError: rockets_SSL_sendfile(): Argument #3 ($offset) must be greater than or equal to 0
ValueError: rockets_SSL_sendfile(): Argument #1 ($ssl) must be a valid TLS connection
