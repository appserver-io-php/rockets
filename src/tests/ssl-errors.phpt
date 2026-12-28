--TEST--
TLS: errors and wrong use
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!function_exists("rockets_SSL_new")) die("skip built without TLS"); ?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
$ctx = server_ctx();
echo "files\n";
foreach ([['server.crt', 'client.key'], ['server.crt', 'encrypted.key'], ['server.crt', 'missing.key'],
          ['missing.crt', 'server.key'], ['server.key', 'server.key'], ['create.sh', 'server.key']] as [$crt, $key]) {
    $new = rockets_SSL_CTX_new();
    $r = rockets_SSL_CTX_use_certificate_file($new, CERTIFICATES . $crt);
    if ($r === 0) $r = rockets_SSL_CTX_use_PrivateKey_file($new, CERTIFICATES . $key);
    echo "$crt, $key: $r ", rockets_SSL_error(), "\n";
}
var_dump(rockets_SSL_CTX_load_verify_locations($new, CERTIFICATES . 'missing'), rockets_SSL_CTX_load_verify_locations($new));

echo "\nhandles\n";
$ssl = rockets_SSL_new($ctx);
thrown(fn() => rockets_SSL_new($ssl));
thrown(fn() => rockets_SSL_read($ctx));
foreach ([0, -1, 1, 3, PHP_INT_MAX, PHP_INT_MIN] as $handle) {
    thrown(fn() => rockets_SSL_free($handle));
}
rockets_SSL_free($ssl);
thrown(fn() => rockets_SSL_free($ssl));
$next = rockets_SSL_new($ctx); // takes the same place
thrown(fn() => rockets_SSL_write($ssl, 'x'));
rockets_SSL_free($next);
thrown(fn() => rockets_SSL_CTX_set_options($ctx, ROCKETS_SSL_OP_NO_TICKET)); // has been used
rockets_SSL_CTX_free($ctx);
thrown(fn() => rockets_SSL_new($ctx));

echo "\narguments\n";
$ctx = server_ctx();
thrown(fn() => rockets_SSL_CTX_set_min_proto_version($ctx, 0x301));
thrown(fn() => rockets_SSL_CTX_set_verify($ctx, 2));
var_dump((rockets_SSL_CTX_set_options($ctx, ROCKETS_SSL_OP_NO_TICKET) & ROCKETS_SSL_OP_NO_TICKET) !== 0);
$ssl = rockets_SSL_new($ctx);
thrown(fn() => rockets_SSL_connect($ssl, ''));
thrown(fn() => rockets_SSL_connect($ssl, "a\0b"));
thrown(fn() => rockets_SSL_read($ssl, 0));
thrown(fn() => rockets_SSL_set_fd($ssl, 1 << 40));

echo "\nconnections\n";
$ssl = rockets_SSL_new($ctx);
var_dump(rockets_SSL_accept($ssl), rockets_SSL_error()); // no socket
[$a, $b] = pair();
$ssl = rockets_SSL_new($ctx);
rockets_SSL_set_fd($ssl, $a);
rockets_send($b, "GET / HTTP/1.1\r\n\r\n");
var_dump(rockets_SSL_accept($ssl), rockets_SSL_error(), rockets_SSL_get_error($ssl) === ROCKETS_SSL_ERROR_SSL);
rockets_SSL_CTX_load_verify_locations(rockets_SSL_CTX_new(), 'missing'); // another error in between
var_dump(rockets_SSL_accept($ssl), rockets_SSL_error()); // still the first reason

[$a, $b] = pair();
$ssl = rockets_SSL_new($ctx);
rockets_SSL_set_fd($ssl, $a);
rockets_close($b);
var_dump(rockets_SSL_accept($ssl), rockets_SSL_error());

[$a, $b] = pair();
$ssl = rockets_SSL_new($ctx);
rockets_SSL_set_fd($ssl, $a);
rockets_setsockopt($a, SOL_SOCKET, SO_RCVTIMEO, 30);
var_dump(rockets_SSL_accept($ssl), rockets_SSL_get_error($ssl) === ROCKETS_SSL_ERROR_WANT_READ, rockets_errno() === SOCKET_EAGAIN); // timeout

// The connection breaks without a proper end: this must not look like the end of the data.
[$a, $b] = pair(false);
rockets_SSL_set_fd($server = rockets_SSL_new($ctx), $a);
rockets_SSL_set_fd($client = rockets_SSL_new(client_ctx()), $b);
handshake($server, $client);
rockets_SSL_write($client, 'half of');
var_dump(read_wait($server));
rockets_shutdown($b, 1);
var_dump(read_wait($server), rockets_SSL_error());
?>
--EXPECT--

files
server.crt, client.key: -1 key values mismatch
server.crt, encrypted.key: -1 interrupted or cancelled
server.crt, missing.key: -1 No such file or directory
missing.crt, server.key: -1 No such file or directory
server.key, server.key: -1 no start line
create.sh, server.key: -1 no start line
int(-1)
int(0)

handles
ValueError: rockets_SSL_new(): Argument #1 ($ctx) must be a valid TLS context
ValueError: rockets_SSL_read(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_free(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_free(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_free(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_free(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_free(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_free(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_free(): Argument #1 ($ssl) must be a valid TLS connection
ValueError: rockets_SSL_write(): Argument #1 ($ssl) must be a valid TLS connection
Error: The TLS context has been used and cannot be changed any more
ValueError: rockets_SSL_new(): Argument #1 ($ctx) must be a valid TLS context

arguments
ValueError: rockets_SSL_CTX_set_min_proto_version(): Argument #2 ($version) must be either ROCKETS_TLS1_2 or ROCKETS_TLS1_3
ValueError: rockets_SSL_CTX_set_verify(): Argument #2 ($mode) must be ROCKETS_SSL_VERIFY_NONE, or ROCKETS_SSL_VERIFY_PEER optionally with ROCKETS_SSL_VERIFY_FAIL_IF_NO_PEER_CERT
bool(true)
ValueError: rockets_SSL_connect(): Argument #2 ($host) must not be empty
ValueError: rockets_SSL_connect(): Argument #2 ($host) must not contain any null bytes
ValueError: rockets_SSL_read(): Argument #2 ($length) must be greater than 0
ValueError: rockets_SSL_set_fd(): Argument #2 ($fd) must be between -2147483648 and 2147483647

connections
int(-1)
string(16) "read bio not set"
int(-1)
string(12) "http request"
bool(true)
int(-1)
string(12) "http request"
int(-1)
string(28) "unexpected eof while reading"
int(-1)
bool(true)
bool(true)
string(7) "half of"
int(-1)
string(28) "unexpected eof while reading"
