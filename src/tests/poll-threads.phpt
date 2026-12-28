--TEST--
several threads serve many connections with one poller
--EXTENSIONS--
sockets
rockets
fhreads
--FILE--
<?php
require __DIR__ . '/helpers.inc';
class Server extends Thread {
    public int $served = 0;
    public function __construct(private int $poll, private int $server) {}
    public function run(): void {
        for (;;) {
            foreach (rockets_poll_wait($this->poll, -1, 1) as $fd => $events) {
                if ($fd === $this->server) {
                    while (($client = rockets_accept($this->server, false)) >= 0) {
                        rockets_poll_set($this->poll, $client, ROCKETS_POLL_IN | ROCKETS_POLL_ONESHOT);
                    }
                    rockets_poll_set($this->poll, $fd, ROCKETS_POLL_IN | ROCKETS_POLL_ONESHOT);
                    continue;
                }
                $data = rockets_recv($fd);
                if ($data === 'quit') {
                    return;
                }
                if ($data === '' || $data === -1) {
                    rockets_close($fd);
                    continue;
                }
                rockets_send($fd, strrev($data));
                $this->served++;
                rockets_poll_set($this->poll, $fd, ROCKETS_POLL_IN | ROCKETS_POLL_ONESHOT);
            }
        }
    }
}
[$server, $port] = server();
rockets_set_blocking($server, false);
$poll = rockets_poll_create();
rockets_poll_set($poll, $server, ROCKETS_POLL_IN | ROCKETS_POLL_ONESHOT);
$workers = [];
for ($i = 0; $i < 6; $i++) {
    $workers[$i] = new Server($poll, $server);
    $workers[$i]->start(PTHREADS_INHERIT_ALL);
}
$clients = [];
for ($i = 0; $i < 50; $i++) {
    $clients[$i] = rockets_socket(AF_INET, SOCK_STREAM);
    rockets_connect($clients[$i], '127.0.0.1', $port);
}
$ok = 0;
for ($round = 0; $round < 20; $round++) {
    foreach ($clients as $i => $fd) rockets_send($fd, "round $round client $i");
    foreach ($clients as $i => $fd) $ok += rockets_recv($fd) === strrev("round $round client $i");
}
for ($i = 0; $i < 6; $i++) rockets_send($clients[$i], 'quit');
$served = 0;
foreach ($workers as $worker) {
    $worker->join();
    $served += $worker->served;
}
var_dump($ok, $served);
?>
--EXPECT--
int(1000)
int(1000)
