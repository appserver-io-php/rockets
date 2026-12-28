--TEST--
rockets_sendfile()
--EXTENSIONS--
sockets
rockets
--INI--
open_basedir={PWD}
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$a, $b] = pair();
$path = __DIR__ . '/sendfile.tmp';
file_put_contents($path, '0123456789');
foreach ([[], [3], [3, 4], [8, 100], [10], [11, 1]] as $part) {
    var_dump($n = rockets_sendfile($a, $path, ...$part));
    if ($n) var_dump(rockets_recv($b));
}
chdir(__DIR__);
var_dump(rockets_sendfile($a, 'sendfile.tmp'), rockets_recv($b));
file_put_contents($path, '');
var_dump(rockets_sendfile($a, $path));

// Larger than the buffers: only a part is sent, the rest follows.
$data = random_bytes(5000000);
file_put_contents($path, $data);
rockets_set_blocking($a, false);
rockets_set_blocking($b, false);
$sent = $calls = 0;
$received = '';
while ($sent < strlen($data)) {
    $n = rockets_sendfile($a, $path, $sent);
    if ($n > 0) {
        $sent += $n;
        $calls++;
    } elseif (rockets_errno() !== SOCKET_EAGAIN) {
        die('errno ' . rockets_errno());
    }
    while (is_string($part = rockets_recv($b, 100000))) $received .= $part;
}
rockets_close($a);
rockets_set_blocking($b, true);
var_dump($calls > 1, $received . recv_all($b) === $data);

var_dump(rockets_sendfile($b, __DIR__ . '/missing'), rockets_errno() === 2);
var_dump(rockets_sendfile($b, __DIR__), rockets_errno() === 22);
var_dump(rockets_sendfile(-1, $path), rockets_errno() === 9);
var_dump(rockets_sendfile($b, '/etc/hosts'), rockets_errno() === 1);
thrown(fn() => rockets_sendfile($b, $path, -1));
thrown(fn() => rockets_sendfile($b, $path, 0, -1));
thrown(fn() => rockets_sendfile($b, "x\0y"));
?>
--CLEAN--
<?php @unlink(__DIR__ . '/sendfile.tmp'); ?>
--EXPECTF--
int(10)
string(10) "0123456789"
int(7)
string(7) "3456789"
int(4)
string(4) "3456"
int(2)
string(2) "89"
int(0)
int(0)
int(10)
string(10) "0123456789"
int(0)
bool(true)
bool(true)
int(-1)
bool(true)
int(-1)
bool(true)
int(-1)
bool(true)

Warning: rockets_sendfile(): open_basedir restriction in effect. File(/etc/hosts) is not within the allowed path(s): (%s) in %s on line %d
int(-1)
bool(true)
ValueError: rockets_sendfile(): Argument #3 ($offset) must be greater than or equal to 0
ValueError: rockets_sendfile(): Argument #4 ($length) must be greater than or equal to 0
ValueError: rockets_sendfile(): Argument #2 ($path) must not contain any null bytes
