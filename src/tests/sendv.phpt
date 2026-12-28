--TEST--
rockets_sendv()
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
require __DIR__ . '/helpers.inc';
[$a, $b] = pair();
$body = "bo\0dy";
var_dump(rockets_sendv($a, ['header ', '', 'x' => &$body, '!']), rockets_recv($b) === "header bo\0dy!");
var_dump(rockets_sendv($a, []), rockets_sendv($a, ['', '']));
var_dump(rockets_sendv($a, array_fill(0, 2000, 'ab'))); // the system takes 1024 parts
var_dump(strlen(rockets_recv($b, 2048, MSG_WAITALL)));
$mixed = ['a', 1];
thrown(fn() => rockets_sendv($a, $mixed));
var_dump($mixed);
var_dump(rockets_sendv(-1, ['x']), rockets_errno());
?>
--EXPECT--
int(13)
bool(true)
int(0)
int(0)
int(2048)
int(2048)
TypeError: rockets_sendv(): Argument #2 ($parts) must contain only strings, int given
array(2) {
  [0]=>
  string(1) "a"
  [1]=>
  int(1)
}
int(-1)
int(9)
