--TEST--
a connection from accept to close
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$server, $port] = server();
$client = stream_socket_client("tcp://127.0.0.1:$port");
$fd = rockets_accept($server);
var_dump($fd > $server);
fwrite($client, "hello\0world");
var_dump(rockets_recv($fd) === "hello\0world");
var_dump(rockets_send($fd, "answer\0binary"));
var_dump(fread($client, 100) === "answer\0binary");
fclose($client);
var_dump(rockets_recv($fd)); // the peer has closed
var_dump(rockets_close($fd), rockets_close($server));
var_dump(rockets_close($server)); // already closed
?>
--EXPECT--
bool(true)
bool(true)
int(13)
bool(true)
string(0) ""
int(0)
int(0)
int(-1)
