<?php

/**
 * Compares rockets with what PHP has: the extension sockets, and its streams for TLS.
 *
 *     php bench/bench.php                all groups, about a minute
 *     php bench/bench.php files tls      only some of them: calls, parts, files, poll, tls
 *
 * Needs the extensions sockets and rockets, for TLS also openssl. Every value is the best one of several rounds, in which
 * the candidates run in random order, so other programs disturb all of them alike. Everything runs on one computer and through the
 * loopback interface. This shows what a function costs, not how fast a network is.
 */

const CERTIFICATES = __DIR__ . '/../src/tests/certificates/';
const ROUNDS = 5;

if (($argv[1] ?? '') === '--peer') {
    peer(...array_slice($argv, 2));
    exit;
}

/** Runs all candidates in turns, returns the best result of each. A result is an array of numbers, less is better. */
function compare(array $candidates, int $rounds = ROUNDS): array
{
    $best = array_fill_keys(array_keys($candidates), []);
    $names = array_keys($candidates);
    for ($round = 0; $round < $rounds; $round++) {
        shuffle($names); // who runs first can have an advantage
        foreach ($names as $name) {
            foreach ((array) $candidates[$name]() as $i => $value) {
                $best[$name][$i] = min($best[$name][$i] ?? INF, $value);
            }
        }
    }
    return $best;
}

function line(string $title, array $best, string $format, int $column = 0): void
{
    echo str_pad($title, 34);
    foreach ($best as $name => $values) {
        echo str_pad($name . ' ' . sprintf($format, $values[$column]), 27);
    }
    $values = array_column($best, $column);
    printf("factor %.2f\n", $values[0] / end($values));
}

/** Microseconds per call. */
function per_call(int $count, callable $f): float
{
    $start = hrtime(true);
    $f($count);
    return (hrtime(true) - $start) / 1000 / $count;
}

/** CPU time of this process in microseconds. */
function cpu(): float
{
    $r = getrusage();
    return ($r['ru_utime.tv_sec'] + $r['ru_stime.tv_sec']) * 1e6 + $r['ru_utime.tv_usec'] + $r['ru_stime.tv_usec'];
}

function listener(int $backlog = 128): array
{
    $fd = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
    rockets_bind($fd, '127.0.0.1', 0);
    rockets_listen($fd, $backlog);
    return [$fd, rockets_getsockname($fd)[1]];
}

/** Two connected descriptors. */
function pair(): array
{
    [$server, $port] = listener();
    $client = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
    rockets_connect($client, '127.0.0.1', $port);
    $connection = rockets_accept($server);
    rockets_close($server);
    foreach ([$client, $connection] as $fd) {
        rockets_setsockopt($fd, SOL_TCP, TCP_NODELAY, 1);
    }
    return [$connection, $client];
}

/** The same with objects of the extension sockets. */
function socket_pair(): array
{
    $server = socket_create_listen(0);
    socket_getsockname($server, $ip, $port);
    $client = socket_create(AF_INET, SOCK_STREAM, SOL_TCP);
    socket_connect($client, '127.0.0.1', $port);
    $connection = socket_accept($server);
    foreach ([$client, $connection] as $socket) {
        socket_set_option($socket, SOL_TCP, TCP_NODELAY, 1);
    }
    return [$connection, $client];
}

/** Another process, that plays the client. */
function start_peer(string|int ...$arguments)
{
    $extensions = [];
    foreach (['sockets', 'rockets'] as $name) {
        $file = getenv("BENCH_$name"); // paths of extensions that php.ini does not load
        if ($file) {
            array_push($extensions, '-d', "extension=$file");
        }
    }
    return proc_open([PHP_BINARY, ...$extensions, __FILE__, '--peer', ...array_map('strval', $arguments)], [STDIN, STDOUT, STDERR], $pipes);
}

function peer(string $what, string $port, string $count, string $size = '0'): void
{
    $connect = function () use ($port): int {
        $fd = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
        rockets_connect($fd, '127.0.0.1', (int) $port) === 0 || die("cannot connect\n");
        rockets_setsockopt($fd, SOL_TCP, TCP_NODELAY, 1);
        return $fd;
    };
    if ($what === 'sink') { // reads $size bytes and confirms them, $count times
        $fd = $connect();
        for ($i = 0; $i < $count; $i++) {
            for ($n = 0; $n < $size; $n += strlen($data)) {
                if (!is_string($data = rockets_recv($fd, 262144)) || $data === '') {
                    return;
                }
            }
            rockets_send($fd, '.');
        }
        return;
    }
    if ($what === 'resume') { // PHP's client, because that can keep sessions
        $session = null;
        for ($i = 0; $i < $count; $i++) {
            $options = ['cafile' => CERTIFICATES . 'ca.crt', 'session_new_cb' => function ($stream, $new) use (&$session) { $session = $new; }];
            $client = stream_socket_client("tls://localhost:$port", $code, $message, 5, STREAM_CLIENT_CONNECT,
                stream_context_create(['ssl' => $session ? $options + ['session_data' => $session] : $options]));
            fwrite($client, 'x');
            fread($client, 1);
            fclose($client);
        }
        return;
    }
    $ctx = rockets_SSL_CTX_new();
    rockets_SSL_CTX_load_verify_locations($ctx, CERTIFICATES . 'ca.crt');
    for ($i = 0; $i < $count; $i++) {
        $ssl = rockets_SSL_new($ctx);
        rockets_SSL_set_fd($ssl, $fd = $connect());
        rockets_SSL_connect($ssl, 'localhost') === 0 || die(rockets_SSL_error() . "\n");
        if ($what === 'upload') {
            for ($data = str_repeat('x', 65536), $n = 0; $n < $size; $n += 65536) {
                rockets_SSL_write($ssl, $data);
            }
            rockets_SSL_read($ssl);
        } else {
            rockets_SSL_write($ssl, 'x');
            for ($n = 0; $n < $size && is_string($data = rockets_SSL_read($ssl)) && $data !== ''; $n += strlen($data));
            rockets_SSL_write($ssl, 'x');
        }
        rockets_SSL_free($ssl);
        rockets_close($fd);
    }
}

$groups = array_slice($argv, 1) ?: ['calls', 'parts', 'files', 'poll', 'tls'];
echo 'PHP ', PHP_VERSION, ' (', PHP_ZTS ? 'ZTS' : 'NTS', ', JIT ', opcache_get_status(false)['jit']['on'] ?? false ? 'on' : 'off', '), ',
    php_uname('s'), ' ', php_uname('m'), "\n";

if (in_array('calls', $groups)) {
    echo "\nCalls: microseconds, sockets / rockets\n";
    [$a, $b] = pair();
    [$sa, $sb] = socket_pair();
    line('getsockopt', compare([
        'sockets' => fn() => per_call(200000, function ($n) use ($sa) { while ($n--) socket_get_option($sa, SOL_SOCKET, SO_KEEPALIVE); }),
        'rockets' => fn() => per_call(200000, function ($n) use ($a) { while ($n--) rockets_getsockopt($a, SOL_SOCKET, SO_KEEPALIVE); }),
    ]), '%.3f');
    foreach ([64, 1024, 16384] as $size) {
        $data = str_repeat('x', $size);
        line("send + recv, $size bytes", compare([
            'sockets' => fn() => per_call(20000, function ($n) use ($sa, $sb, $data, $size) {
                while ($n--) { socket_send($sa, $data, $size, 0); socket_recv($sb, $r, 65536, 0); }
            }),
            'rockets' => fn() => per_call(20000, function ($n) use ($a, $b, $data) {
                while ($n--) { rockets_send($a, $data); rockets_recv($b, 65536); }
            }),
        ]), '%.2f');
    }
    $server = socket_create_listen(0, 1024);
    socket_getsockname($server, $ip, $port);
    [$fd, $rport] = listener(1024);
    $connect = function (int $port): int {
        $client = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
        rockets_connect($client, '127.0.0.1', $port);
        return $client;
    };
    line('connect + accept + close', compare([
        'sockets' => fn() => per_call(60, function ($n) use ($server, $connect, $port) {
            while ($n--) { $c = $connect($port); socket_close(socket_accept($server)); rockets_close($c); }
        }),
        'rockets' => fn() => per_call(60, function ($n) use ($fd, $connect, $rport) {
            while ($n--) { $c = $connect($rport); rockets_close(rockets_accept($fd)); rockets_close($c); }
        }),
    ], 12), '%.1f');
}

if (in_array('parts', $groups)) {
    echo "\nHeader (200 bytes) and body: microseconds for sending and receiving, two sends / one string / rockets_sendv\n";
    [$a, $b] = pair();
    rockets_setsockopt($a, SOL_SOCKET, SO_SNDBUF, 1 << 20);
    rockets_setsockopt($b, SOL_SOCKET, SO_RCVBUF, 1 << 20);
    $header = str_repeat('h', 200);
    foreach ([1000, 16000, 128000] as $size) {
        $body = str_repeat('b', $size);
        $receive = function () use ($b, $size) { for ($n = 0; $n < $size + 200; $n += strlen(rockets_recv($b, 262144))); };
        $count = $size > 100000 ? 3000 : 10000;
        line("$size bytes", compare([
            'two' => fn() => per_call($count, function ($n) use ($a, $header, $body, $receive) {
                while ($n--) { rockets_send($a, $header); rockets_send($a, $body); $receive(); }
            }),
            'joined' => fn() => per_call($count, function ($n) use ($a, $header, $body, $receive) {
                while ($n--) { rockets_send($a, $header . $body); $receive(); }
            }),
            'sendv' => fn() => per_call($count, function ($n) use ($a, $header, $body, $receive) {
                while ($n--) { rockets_sendv($a, [$header, $body]); $receive(); }
            }),
        ]), '%.2f');
    }
}

if (in_array('files', $groups)) {
    echo "\nFiles: CPU time of the server in microseconds, file_get_contents + send / rockets_sendfile\n";
    $path = tempnam(sys_get_temp_dir(), 'rockets');
    foreach ([[10000, 5000], [100000, 2000], [1000000, 400], [20000000, 20]] as [$size, $count]) {
        file_put_contents($path, random_bytes($size));
        [$server, $port] = listener();
        $peer = start_peer('sink', $port, $count * ROUNDS * 2, $size);
        $fd = rockets_accept($server);
        rockets_setsockopt($fd, SOL_TCP, TCP_NODELAY, 1);
        $run = function (callable $send) use ($count, $fd) {
            $cpu = cpu();
            for ($i = 0; $i < $count; $i++) {
                $send();
                rockets_recv($fd, 1);
            }
            return (cpu() - $cpu) / $count;
        };
        line(number_format($size) . ' bytes', compare([
            'read+send' => fn() => $run(function () use ($fd, $path, $size) {
                $data = file_get_contents($path);
                for ($n = rockets_send($fd, $data); $n < $size; $n += rockets_send($fd, substr($data, $n)));
            }),
            'sendfile' => fn() => $run(function () use ($fd, $path, $size) {
                for ($n = 0; $n < $size; $n += rockets_sendfile($fd, $path, $n));
            }),
        ]), '%.1f');
        rockets_close($fd);
        rockets_close($server);
        proc_close($peer);
    }
    unlink($path);
}

if (in_array('poll', $groups)) {
    echo "\nWaiting, one of many connections is ready: microseconds, socket_select / rockets_poll_wait\n";
    foreach ([1, 10, 100, 450] as $count) { // select() ends at descriptor 1023
        $poll = rockets_poll_create();
        $ours = $theirs = [];
        for ($i = 0; $i < $count; $i++) {
            $ours[$i] = pair();
            rockets_poll_set($poll, $ours[$i][0], ROCKETS_POLL_IN);
        }
        $rockets = fn() => per_call(5000, function ($n) use ($poll, $ours, $count) {
            while ($n--) {
                rockets_send($ours[$n % $count][1], 'x');
                foreach (rockets_poll_wait($poll) as $fd => $events) rockets_recv($fd);
            }
        });
        $r = compare(['rockets' => $rockets])['rockets'];
        foreach ($ours as [$x, $y]) { rockets_close($x); rockets_close($y); }
        rockets_close($poll);
        $servers = [];
        for ($i = 0; $i < $count; $i++) {
            [$servers[$i], $theirs[$i]] = socket_pair();
        }
        $s = compare(['sockets' => fn() => per_call(5000, function ($n) use ($servers, $theirs, $count) {
            while ($n--) {
                socket_send($theirs[$n % $count], 'x', 1, 0);
                $read = $servers;
                $none = null;
                socket_select($read, $none, $none, null);
                foreach ($read as $socket) socket_recv($socket, $data, 128, 0);
            }
        })])['sockets'];
        line("$count connections", ['select' => $s, 'poll' => $r], '%.2f');
        unset($servers, $theirs);
    }
}

if (in_array('tls', $groups)) {
    $ctx = rockets_SSL_CTX_new();
    rockets_SSL_CTX_use_certificate_file($ctx, CERTIFICATES . 'server.crt');
    rockets_SSL_CTX_use_PrivateKey_file($ctx, CERTIFICATES . 'server.key');
    $stream_ctx = stream_context_create(['ssl' => ['local_cert' => CERTIFICATES . 'server.crt', 'local_pk' => CERTIFICATES . 'server.key',
        'session_id_context' => 'bench']]);
    $info = null;
    $rockets = function (string $what, int $count, int $size, callable $serve) use ($ctx, &$info) {
        [$server, $port] = listener(1024);
        $peer = start_peer($what, $port, $count, $size);
        for ($i = 0; $i < $count; $i++) {
            $fd = rockets_accept($server);
            if ($i === 0) [$cpu, $start] = [cpu(), hrtime(true)]; // the start of the peer does not count
            rockets_setsockopt($fd, SOL_TCP, TCP_NODELAY, 1);
            $ssl = rockets_SSL_new($ctx);
            rockets_SSL_set_fd($ssl, $fd);
            rockets_SSL_accept($ssl) === 0 || die(rockets_SSL_error() . "\n");
            $serve($ssl);
            $info = rockets_SSL_get_info($ssl);
            rockets_SSL_shutdown($ssl);
            rockets_SSL_free($ssl);
            rockets_close($fd);
        }
        $result = [cpu() - $cpu, (hrtime(true) - $start) / 1000];
        rockets_close($server);
        proc_close($peer);
        return $result;
    };
    $streams = function (string $what, int $count, int $size, callable $serve) use ($stream_ctx) {
        $server = stream_socket_server('tcp://127.0.0.1:0', $code, $message, STREAM_SERVER_BIND | STREAM_SERVER_LISTEN, $stream_ctx);
        $peer = start_peer($what, substr(strrchr(stream_socket_get_name($server, false), ':'), 1), $count, $size);
        for ($i = 0; $i < $count; $i++) {
            $client = stream_socket_accept($server);
            if ($i === 0) [$cpu, $start] = [cpu(), hrtime(true)];
            stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_SERVER) || die("no TLS\n");
            $serve($client);
            fclose($client);
        }
        $result = [cpu() - $cpu, (hrtime(true) - $start) / 1000];
        proc_close($peer);
        return $result;
    };
    $div = fn(array $result, float $by) => array_map(fn($x) => $x / $by, $result);

    echo "\nTLS: CPU time of the server, PHP's streams / rockets\n";
    foreach (['full' => 'handshake', 'resumed' => 'resume'] as $title => $what) {
        if ($what === 'resume' && !class_exists('Openssl\Session')) continue;
        line("$title handshake, microseconds", compare([
            'streams' => fn() => $div($streams($what, 300, 1, function ($c) { fread($c, 1); fwrite($c, 'x'); }), 300),
            'rockets' => fn() => $div($rockets($what, 300, 1, function ($s) { rockets_SSL_read($s); rockets_SSL_write($s, 'x'); }), 300),
        ]), '%.0f');
        echo "  rockets: $info[version], $info[cipher], $info[group], ", $info['resumed'] ? "resumed\n" : "not resumed\n";
    }
    $total = 1 << 29;
    $data = str_repeat('d', 65536);
    $best = compare([
        'streams' => fn() => $div($streams('download', 1, $total, function ($c) use ($total, $data) {
            for ($n = 0; $n < $total; $n += fwrite($c, $data));
            fread($c, 1);
        }), 1000 * $total / 1e9),
        'rockets' => fn() => $div($rockets('download', 1, $total, function ($s) use ($total, $data) {
            for ($n = 0; $n < $total; $n += rockets_SSL_write($s, $data));
            rockets_SSL_read($s);
        }), 1000 * $total / 1e9),
    ]);
    line('sending, ms CPU per GB', $best, '%.0f');
    line('sending, ms per GB', $best, '%.0f', 1);
    $best = compare([
        'streams' => fn() => $div($streams('upload', 1, $total, function ($c) use ($total) {
            stream_set_read_buffer($c, 0);
            for ($n = 0; $n < $total; $n += strlen(fread($c, 65536)));
            fwrite($c, 'x');
        }), 1000 * $total / 1e9),
        'rockets' => fn() => $div($rockets('upload', 1, $total, function ($s) use ($total) {
            for ($n = 0; $n < $total; $n += strlen(rockets_SSL_read($s)));
            rockets_SSL_write($s, 'x');
        }), 1000 * $total / 1e9),
    ]);
    line('receiving, ms CPU per GB', $best, '%.0f');
    line('receiving, ms per GB', $best, '%.0f', 1);
}
