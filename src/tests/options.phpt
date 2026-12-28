--TEST--
socket options
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
$fd = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
foreach ([[SOL_SOCKET, SO_REUSEADDR], [SOL_SOCKET, SO_KEEPALIVE], [SOL_TCP, TCP_NODELAY]] as [$level, $option]) {
    var_dump(rockets_getsockopt($fd, $level, $option));
    var_dump(rockets_setsockopt($fd, $level, $option, true));
    var_dump(rockets_getsockopt($fd, $level, $option) > 0); // some systems return the bit of the option
    var_dump(rockets_setsockopt($fd, $level, $option, 0));
    var_dump(rockets_getsockopt($fd, $level, $option));
}
var_dump(rockets_getsockopt($fd, SOL_SOCKET, SO_TYPE) === SOCK_STREAM);
var_dump(rockets_setsockopt($fd, SOL_SOCKET, 99999, 1), rockets_getsockopt($fd, SOL_SOCKET, 99999));
rockets_close($fd);
?>
--EXPECT--
int(0)
int(0)
bool(true)
int(0)
int(0)
int(0)
int(0)
bool(true)
int(0)
int(0)
int(0)
int(0)
bool(true)
int(0)
int(0)
bool(true)
int(-1)
int(-1)
