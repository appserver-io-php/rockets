--TEST--
rockets_connect(), addresses, rockets_shutdown() and rockets_errno()
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$server, $port] = server();
$client = rockets_socket(AF_INET, SOCK_STREAM);
var_dump(rockets_getpeername($client), rockets_errno() === SOCKET_ENOTCONN);
var_dump(rockets_connect($client, '127.0.0.1', $port));
$fd = rockets_accept($server);
var_dump(rockets_getpeername($client) === ['127.0.0.1', $port]);
var_dump(rockets_getpeername($fd) === rockets_getsockname($client));

rockets_send($client, 'last words');
var_dump(rockets_shutdown($client, 1));
var_dump(recv_all($fd));
rockets_send($fd, 'answer'); // the other direction is still open
rockets_close($fd);
var_dump(recv_all($client));
thrown(fn() => rockets_shutdown($client, 3));

rockets_close($server);
$client = rockets_socket(AF_INET, SOCK_STREAM);
var_dump(rockets_connect($client, '127.0.0.1', $port), rockets_errno() === SOCKET_ECONNREFUSED);
thrown(fn() => rockets_connect($client, 'localhost', $port));
[$unix] = stream_socket_pair(STREAM_PF_UNIX, STREAM_SOCK_STREAM, 0);
var_dump(rockets_errno() === SOCKET_ECONNREFUSED); // still that of the last failure
?>
--EXPECT--
int(-1)
bool(true)
int(0)
bool(true)
bool(true)
int(0)
string(10) "last words"
string(6) "answer"
ValueError: rockets_shutdown(): Argument #2 ($how) must be between 0 and 2
int(-1)
bool(true)
ValueError: rockets_connect(): Argument #2 ($ip) must be a valid IPv4 address
bool(true)
