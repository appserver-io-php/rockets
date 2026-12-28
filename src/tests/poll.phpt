--TEST--
pollers
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
const IN = ROCKETS_POLL_IN, OUT = ROCKETS_POLL_OUT, HUP = ROCKETS_POLL_HUP;
/* The events with names instead of descriptors. */
function wait(int $timeout = 1000): string {
    global $poll, $names;
    $all = [];
    foreach (rockets_poll_wait($poll, $timeout) as $fd => $events) {
        $all[] = $names[$fd] . ':' . ($events & IN ? ' in' : '') . ($events & OUT ? ' out' : '') . ($events & HUP ? ' hup' : '');
    }
    sort($all);
    return $all ? implode(', ', $all) : '-';
}
$poll = rockets_poll_create();
[$server, $port] = server();
[$a, $b] = pair();
$names = [$server => 'server', $a => 'a', $b => 'b'];

var_dump(rockets_poll_wait($poll, 0));
$start = hrtime(true);
echo wait(50), ' ', (hrtime(true) - $start) / 1e6 > 40 ? 'after a while' : 'too early', "\n";

echo "level: ";
rockets_poll_set($poll, $server, IN);
rockets_poll_set($poll, $a, IN);
$client = stream_socket_client("tcp://127.0.0.1:$port");
echo wait(), ' | ';
rockets_send($b, 'x');
usleep(20000);
echo wait(), ' | ', wait(), ' | ';
rockets_close(rockets_accept($server));
rockets_recv($a);
echo wait(0), "\n";

echo "changes: ";
rockets_poll_set($poll, $a, OUT);
echo wait(), ' | ';
rockets_send($b, 'x');
usleep(20000);
echo wait(), ' | ';
rockets_poll_set($poll, $a, IN | OUT);
echo wait(), ' | ';
var_dump(rockets_poll_set($poll, $a, 0), rockets_poll_set($poll, $a, 0));
echo wait(0), "\n";

echo "one shot: ";
rockets_poll_set($poll, $a, IN | ROCKETS_POLL_ONESHOT);
echo wait(), ' | ', wait(0), ' | ';
rockets_poll_set($poll, $a, IN | ROCKETS_POLL_ONESHOT);
echo wait(), ' | ', wait(0), "\n";

echo "edge: ";
rockets_poll_set($poll, $a, IN | ROCKETS_POLL_EDGE);
echo wait(), ' | ', wait(0), ' | ';
rockets_send($b, 'y');
echo wait(), ' | ', wait(0), "\n";

echo "end: ";
rockets_recv($a);
rockets_poll_set($poll, $a, IN);
rockets_close($b);
echo wait(), ' | ';
rockets_close($a); // stops watching
echo wait(0), "\n";

echo "many: ";
$fds = [];
for ($i = 0; $i < 20; $i++) {
    [$fds[], $fds[]] = pair();
}
foreach ($fds as $fd) rockets_poll_set($poll, $fd, OUT);
var_dump(count(rockets_poll_wait($poll, 1000, 15)), count(rockets_poll_wait($poll, 1000)) === 40);

var_dump(rockets_poll_set($poll, 99999, IN), rockets_errno());
var_dump(rockets_close($poll), rockets_poll_wait($poll, 0), rockets_errno());
foreach ([HUP, ROCKETS_POLL_ONESHOT, 32, -1, IN | OUT | ROCKETS_POLL_ONESHOT] as $events) {
    thrown(fn() => rockets_poll_set($poll, $server, $events));
}
thrown(fn() => rockets_poll_wait($poll, 0, 0));
thrown(fn() => rockets_poll_wait($poll, 0, 1025));
?>
--EXPECT--
array(0) {
}
- after a while
level: server: in | a: in, server: in | a: in, server: in | -
changes: a: out | a: out | a: in out | int(0)
int(0)
-
one shot: a: in | - | a: in | -
edge: a: in | - | a: in | -
end: a: in hup | -
many: int(15)
bool(true)
int(-1)
int(9)
int(0)
int(-1)
int(9)
ValueError: rockets_poll_set(): Argument #3 ($events) must be 0 or ROCKETS_POLL_IN and/or ROCKETS_POLL_OUT, optionally with ROCKETS_POLL_ONESHOT or ROCKETS_POLL_EDGE
ValueError: rockets_poll_set(): Argument #3 ($events) must be 0 or ROCKETS_POLL_IN and/or ROCKETS_POLL_OUT, optionally with ROCKETS_POLL_ONESHOT or ROCKETS_POLL_EDGE
ValueError: rockets_poll_set(): Argument #3 ($events) must be 0 or ROCKETS_POLL_IN and/or ROCKETS_POLL_OUT, optionally with ROCKETS_POLL_ONESHOT or ROCKETS_POLL_EDGE
ValueError: rockets_poll_set(): Argument #3 ($events) must be 0 or ROCKETS_POLL_IN and/or ROCKETS_POLL_OUT, optionally with ROCKETS_POLL_ONESHOT or ROCKETS_POLL_EDGE
ValueError: rockets_poll_set(): Argument #3 ($events) must contain only one direction with ROCKETS_POLL_ONESHOT
ValueError: rockets_poll_wait(): Argument #3 ($max) must be between 1 and 1024
ValueError: rockets_poll_wait(): Argument #3 ($max) must be between 1 and 1024
