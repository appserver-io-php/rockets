--TEST--
rockets_bind() refuses addresses that it cannot use
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
$fd = rockets_socket(AF_INET, SOCK_STREAM);
thrown(fn() => rockets_bind($fd, 'localhost', 0));
thrown(fn() => rockets_bind($fd, str_repeat('1', 1000), 0));
thrown(fn() => rockets_bind($fd, "127.0.0.1\0", 0));
thrown(fn() => rockets_bind($fd, '::1', 0));
thrown(fn() => rockets_bind($fd, '127.0.0.1', 0, AF_INET6));
thrown(fn() => rockets_bind($fd, '127.0.0.1', 65536));
thrown(fn() => rockets_bind($fd, '127.0.0.1', -1));
thrown(fn() => rockets_bind($fd, '127.0.0.1', 0, AF_UNIX));
[$server, $port] = server();
var_dump(rockets_bind($fd, '127.0.0.1', $port)); // in use
var_dump(rockets_bind($fd, '127.0.0.1', 0));
?>
--EXPECT--
ValueError: rockets_bind(): Argument #2 ($ip) must be a valid IPv4 address
ValueError: rockets_bind(): Argument #2 ($ip) must be a valid IPv4 address
ValueError: rockets_bind(): Argument #2 ($ip) must not contain any null bytes
ValueError: rockets_bind(): Argument #2 ($ip) must be a valid IPv4 address
ValueError: rockets_bind(): Argument #2 ($ip) must be a valid IPv6 address
ValueError: rockets_bind(): Argument #3 ($port) must be between 0 and 65535
ValueError: rockets_bind(): Argument #3 ($port) must be between 0 and 65535
ValueError: rockets_bind(): Argument #4 ($family) must be either AF_INET or AF_INET6
int(-1)
int(0)
