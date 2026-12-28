--TEST--
rockets_send() to a closed connection returns -1, the process survives
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$server, $port] = server();
$client = stream_socket_client("tcp://127.0.0.1:$port");
$fd = rockets_accept($server);
fclose($client);
for ($i = 0; $i < 100 && ($sent = rockets_send($fd, str_repeat('x', 1000))) >= 0; $i++) usleep(1000);
var_dump($sent);
?>
--EXPECT--
int(-1)
