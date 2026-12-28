--TEST--
rockets_recv() with lengths below and above the former buffer of 8192 bytes
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$server, $port] = server();
$client = stream_socket_client("tcp://127.0.0.1:$port");
$fd = rockets_accept($server);
fwrite($client, str_repeat('a', 300));
var_dump(strlen(rockets_recv($fd)));       // 128 by default
var_dump(rockets_recv($fd, 1));
var_dump(strlen(rockets_recv($fd, 171, MSG_WAITALL)));
$data = random_bytes(100000);
fwrite($client, $data);
var_dump(rockets_recv($fd, 100000, MSG_PEEK | MSG_WAITALL) !== '');
var_dump(rockets_recv($fd, 100000, MSG_WAITALL) === $data);
fwrite($client, 'end');
var_dump(rockets_recv($fd, 1000000));
foreach ([0, -1, PHP_INT_MAX] as $length) {
    thrown(fn() => rockets_recv($fd, $length));
}
?>
--EXPECT--
int(128)
string(1) "a"
int(171)
bool(true)
bool(true)
string(3) "end"
ValueError: rockets_recv(): Argument #2 ($length) must be between 1 and 2147483647
ValueError: rockets_recv(): Argument #2 ($length) must be between 1 and 2147483647
ValueError: rockets_recv(): Argument #2 ($length) must be between 1 and 2147483647
