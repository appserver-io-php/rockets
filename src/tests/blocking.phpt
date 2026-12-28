--TEST--
sockets that do not block, and timeouts
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
function again(int $result): bool { return $result === -1 && rockets_errno() === SOCKET_EAGAIN; }
[$server, $port] = server();
var_dump(rockets_set_blocking($server, false), again(rockets_accept($server)));

// A connection does not inherit the mode of the server.
$clients = [];
foreach ([true, false] as $blocking) {
    $clients[] = $client = stream_socket_client("tcp://127.0.0.1:$port");
    while (($fd = rockets_accept($server, $blocking)) < 0) usleep(100);
    rockets_setsockopt($fd, SOL_SOCKET, SO_RCVTIMEO, 60);
    var_dump(rockets_getsockopt($fd, SOL_SOCKET, SO_RCVTIMEO) >= 50); // some systems round
    $start = hrtime(true);
    var_dump(again(rockets_recv($fd)), (hrtime(true) - $start) / 1e6 > 30);
}
var_dump(rockets_getsockopt($fd, SOL_SOCKET, SO_SNDTIMEO));
var_dump(rockets_setsockopt($fd, SOL_SOCKET, SO_SNDTIMEO, 12000), rockets_getsockopt($fd, SOL_SOCKET, SO_SNDTIMEO));
thrown(fn() => rockets_setsockopt($fd, SOL_SOCKET, SO_RCVTIMEO, -1));

// Fill all buffers.
$data = str_repeat('x', 1 << 20);
for ($i = 0; ($sent = rockets_send($fd, $data)) >= 0 && $i < 1000; $i++);
var_dump(again($sent));
var_dump(rockets_set_blocking(-1, true), rockets_errno() === 9);
?>
--EXPECT--
int(0)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
int(0)
int(0)
int(12000)
ValueError: rockets_setsockopt(): Argument #4 ($value) must be greater than or equal to 0
bool(true)
int(-1)
bool(true)
