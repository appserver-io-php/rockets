--TEST--
invalid descriptors and numbers beyond int
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
var_dump(rockets_socket(-1, -1), rockets_bind(-1, '127.0.0.1', 0), rockets_listen(-1), rockets_accept(-1),
    rockets_close(-1), rockets_setsockopt(-1, 0, 0, 0), rockets_getsockopt(-1, 0, 0), rockets_recv(-1), rockets_send(-1, 'x'));
thrown(fn() => rockets_close(1 << 32)); // would be standard input
thrown(fn() => rockets_send(1, 'x', PHP_INT_MIN));
thrown(fn() => rockets_accept('x'));
?>
--EXPECT--
int(-1)
int(-1)
int(-1)
int(-1)
int(-1)
int(-1)
int(-1)
int(-1)
int(-1)
ValueError: rockets_close(): Argument #1 ($fd) must be between -2147483648 and 2147483647
ValueError: rockets_send(): Argument #3 ($flags) must be between -2147483648 and 2147483647
TypeError: rockets_accept(): Argument #1 ($fd) must be of type int, string given
