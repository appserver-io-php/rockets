--TEST--
IPv6
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!@stream_socket_server('tcp://[::1]:0')) die('skip no IPv6'); ?>
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$server, $port] = server('::1', AF_INET6);
$client = stream_socket_client("tcp://[::1]:$port");
$fd = rockets_accept($server);
fwrite($client, 'six');
var_dump(rockets_recv($fd));
?>
--EXPECT--
string(3) "six"
