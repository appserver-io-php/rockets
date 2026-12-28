--TEST--
several threads accept connections on the same socket
--EXTENSIONS--
sockets
rockets
fhreads
--FILE--
<?php
require __DIR__ . '/helpers.inc';
class Acceptor extends Thread {
    public int $served = 0;
    public function __construct(private int $fd) {}
    public function run(): void {
        for (;;) {
            $client = rockets_accept($this->fd);
            $data = recv_all($client);
            if ($data === 'quit') {
                rockets_close($client);
                return;
            }
            for ($answer = strrev($data); $answer !== ''; $answer = substr($answer, $sent)) {
                if (($sent = rockets_send($client, $answer)) < 0) die("send failed\n");
            }
            rockets_close($client);
            $this->served++;
        }
    }
}
[$server, $port] = server();
$acceptors = [];
for ($i = 0; $i < 8; $i++) {
    $acceptors[$i] = new Acceptor($server);
    $acceptors[$i]->start(PTHREADS_INHERIT_ALL);
}
function request(string $data): string {
    global $port;
    $client = stream_socket_client("tcp://127.0.0.1:$port");
    fwrite($client, $data);
    stream_socket_shutdown($client, STREAM_SHUT_WR);
    return stream_get_contents($client);
}
$ok = 0;
for ($i = 0; $i < 400; $i++) {
    $data = "request $i " . str_repeat(chr(65 + $i % 26), $i * 50);
    $ok += request($data) === strrev($data);
}
for ($i = 0; $i < 8; $i++) request('quit');
$served = 0;
foreach ($acceptors as $acceptor) {
    $acceptor->join();
    $served += $acceptor->served;
}
var_dump($ok, $served, rockets_close($server));
?>
--EXPECT--
int(400)
int(400)
int(0)
