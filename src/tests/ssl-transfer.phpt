--TEST--
TLS: handshake, data in both directions, proper end
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!function_exists("rockets_SSL_new")) die("skip built without TLS"); ?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
[$server, $client] = tls_pair($sctx = server_ctx(), $cctx = client_ctx());
var_dump(handshake($server, $client));
foreach ([$server, $client] as $ssl) {
    $info = rockets_SSL_get_info($ssl);
    var_dump(str_starts_with($info['cipher'], 'TLS_'));
    unset($info['cipher'], $info['group']); // depend on the version of OpenSSL
    echo json_encode($info), "\n";
}
var_dump(transfer($client, $server, "hello\0world"));
foreach ([1, 16384, 16385, 3000000] as $length) {
    $data = random_bytes($length);
    var_dump(transfer($server, $client, $data) === $data, transfer($client, $server, $data) === $data);
}
var_dump(rockets_SSL_write($client, ''));

// More has been decrypted than returned. A poller would not notice.
rockets_SSL_write($client, 'abcdef');
while (($first = rockets_SSL_read($server, 2)) === -1) usleep(100);
var_dump($first, rockets_SSL_has_pending($server), rockets_SSL_read($server, 100), rockets_SSL_has_pending($server));
var_dump(rockets_SSL_read($server), rockets_SSL_get_error($server) === ROCKETS_SSL_ERROR_WANT_READ);

// One direction is closed, the other one is not.
var_dump(rockets_SSL_shutdown($client), read_wait($server), rockets_SSL_get_error($server) === ROCKETS_SSL_ERROR_ZERO_RETURN);
rockets_SSL_write($server, 'bye');
var_dump(rockets_SSL_shutdown($server), rockets_SSL_shutdown($server)); // the second one does nothing
var_dump(read_wait($client), read_wait($client));

// Encryption by the kernel changes nothing, wherever it is not available everything works as usual.
$kernel = server_ctx();
rockets_SSL_CTX_set_options($kernel, ROCKETS_SSL_OP_ENABLE_KTLS);
[$server, $client] = tls_pair($kernel, $cctx);
$data = random_bytes(100000);
var_dump(handshake($server, $client), transfer($server, $client, $data) === $data, transfer($client, $server, $data) === $data);

// The context lives as long as its connections.
[$server, $client] = tls_pair($sctx, $cctx);
var_dump(rockets_SSL_CTX_free($sctx), rockets_SSL_CTX_free($cctx), handshake($server, $client), rockets_SSL_free($server), rockets_SSL_free($client));
?>
--EXPECTF--
string(2) "ok"
bool(true)
{"version":"TLSv1.3","alpn":"","host":"localhost","resumed":false}
bool(true)
{"version":"TLSv1.3","alpn":"","host":"localhost","resumed":false}
string(11) "hello%0world"
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
int(0)
string(2) "ab"
bool(true)
string(4) "cdef"
bool(false)
int(-1)
bool(true)
int(0)
string(0) ""
bool(true)
int(0)
int(0)
string(3) "bye"
string(0) ""
string(2) "ok"
bool(true)
bool(true)
int(0)
int(0)
string(2) "ok"
int(0)
int(0)
