--TEST--
programs do not inherit descriptors
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!is_dir('/dev/fd')) die('skip no /dev/fd'); ?>
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$a, $b] = pair();
$poll = rockets_poll_create();
foreach (['connection' => $a, 'client' => $b, 'poller' => $poll] as $name => $fd) {
    exec("test -e /dev/fd/$fd", $output, $status);
    echo "$name: ", $status ? 'not inherited' : 'inherited', "\n";
}
?>
--EXPECT--
connection: not inherited
client: not inherited
poller: not inherited
