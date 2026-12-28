--TEST--
README.md is a web server that sends itself
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!is_file(__DIR__ . '/../../README.md')) die('skip no README.md'); ?>
--FILE--
<?php
$readme = __DIR__ . '/../../README.md';
// The arguments are already quoted for a shell. "exec" replaces the shell, so that the server can be stopped.
$command = 'exec ' . getenv('TEST_PHP_EXECUTABLE_ESCAPED') . ' ' . getenv('TEST_PHP_EXTRA_ARGS')
    . ' ' . escapeshellarg($readme) . ' 127.0.0.1 0';
$process = proc_open($command, [1 => ['pipe', 'w']], $pipes);
$line = fgets($pipes[1]);
if (preg_match('~^http://localhost:(\d+)/$~', $line, $match)) {
    $idle = stream_socket_client("tcp://127.0.0.1:$match[1]");
    for ($i = 0; $i < 3; $i++) {
        var_dump(file_get_contents("http://127.0.0.1:$match[1]/") === file_get_contents($readme));
    }
} else {
    var_dump($line);
}
proc_terminate($process);
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
