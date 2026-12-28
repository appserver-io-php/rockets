--TEST--
TLS: small buffers, both ends send at the same time, nothing is lost or sent twice
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!function_exists("rockets_SSL_new")) die("skip built without TLS"); ?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
mt_srand(5);
$path = __DIR__ . '/ssl-partial.tmp';
$sctx = server_ctx();
$cctx = client_ctx();
for ($round = 0; $round < 6; $round++) {
    [$x, $y] = pair(false);
    // A receive buffer below the size of a packet would only show how long Linux waits then.
    foreach ([$x, $y] as $fd) {
        rockets_setsockopt($fd, SOL_SOCKET, SO_SNDBUF, [4096, 20000, 50000][$round % 3]);
        rockets_setsockopt($fd, SOL_SOCKET, SO_RCVBUF, [20000, 50000, 20000][$round % 3]);
    }
    rockets_SSL_set_fd($server = rockets_SSL_new($sctx), $x);
    rockets_SSL_set_fd($client = rockets_SSL_new($cctx), $y);
    if (($result = handshake($server, $client)) !== 'ok') die("$result\n");
    $data = [$server => random_bytes(900000), $client => random_bytes(700000)];
    file_put_contents($path, $data[$server]);
    $sent = [$server => 0, $client => 0];
    $received = [$server => '', $client => ''];
    $peer = [$server => $client, $client => $server];
    $partial = 0;
    for ($i = 0; $i < 1000000 && (strlen($received[$server]) < 700000 || strlen($received[$client]) < 900000); $i++) {
        foreach ($data as $ssl => $all) {
            if ($sent[$ssl] < strlen($all)) {
                // The rest from there, but not always the same length.
                $n = $round > 2 && $ssl === $server ? rockets_SSL_sendfile($ssl, $path, $sent[$ssl], mt_rand(0, 100000))
                    : rockets_SSL_write($ssl, substr($all, $sent[$ssl], [1, 100, 20000, 65536, 200000][mt_rand(0, 4)]));
                if ($n >= 0) $sent[$ssl] += $n;
                elseif (!wants($ssl)) die('write: ' . rockets_SSL_error() . "\n");
                $partial += wants($ssl);
            }
            for ($j = mt_rand(0, 3); $j > 0 && is_string($part = rockets_SSL_read($ssl, mt_rand(1, 20000))); $j--) $received[$ssl] .= $part;
        }
        if ($i > 10000) usleep(10);
    }
    var_dump($partial > 10, $received[$client] === $data[$server], $received[$server] === $data[$client]);
    rockets_SSL_free($server);
    rockets_SSL_free($client);
    rockets_close($x);
    rockets_close($y);
}
?>
--CLEAN--
<?php @unlink(__DIR__ . '/ssl-partial.tmp'); ?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
