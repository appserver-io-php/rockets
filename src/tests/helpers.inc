<?php
/* A listening socket: [descriptor, port]. */
function server(string $ip = '127.0.0.1', int $family = AF_INET): array {
    $fd = rockets_socket($family, SOCK_STREAM, SOL_TCP);
    if (rockets_bind($fd, $ip, 0, $family) !== 0 || rockets_listen($fd) !== 0) {
        die("cannot listen on $ip\n");
    }
    return [$fd, rockets_getsockname($fd)[1]];
}
/* Both ends of a connection: [descriptor, descriptor]. */
function pair(bool $blocking = true): array {
    [$server, $port] = server();
    $client = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
    rockets_connect($client, '127.0.0.1', $port) === 0 || die("cannot connect\n");
    $connection = rockets_accept($server, $blocking);
    rockets_set_blocking($client, $blocking);
    rockets_setsockopt($client, SOL_TCP, TCP_NODELAY, 1);
    rockets_setsockopt($connection, SOL_TCP, TCP_NODELAY, 1);
    rockets_close($server);
    return [$connection, $client];
}
/* Reads until the peer closes the connection. */
function recv_all(int $fd, int $length = 8192): string {
    for ($all = ''; is_string($data = rockets_recv($fd, $length)) && $data !== ''; $all .= $data);
    return $all;
}
function thrown(callable $f): void {
    try {
        $f();
        echo "nothing thrown\n";
    } catch (Error $e) {
        echo get_class($e), ': ', $e->getMessage(), "\n";
    }
}

/* The rest is for TLS. */
const CERTIFICATES = __DIR__ . '/certificates/';

function server_ctx(string $name = 'server', ?string $key = null): int {
    $ctx = rockets_SSL_CTX_new();
    if (rockets_SSL_CTX_use_certificate_file($ctx, CERTIFICATES . "$name.crt") !== 0
     || rockets_SSL_CTX_use_PrivateKey_file($ctx, CERTIFICATES . ($key ?? $name) . '.key') !== 0) {
        die('certificate: ' . rockets_SSL_error() . "\n");
    }
    return $ctx;
}
function client_ctx(): int {
    $ctx = rockets_SSL_CTX_new();
    rockets_SSL_CTX_load_verify_locations($ctx, CERTIFICATES . 'ca.crt') === 0 || die("no authority\n");
    return $ctx;
}
/* Both ends of a TLS connection that has not begun. They do not block, so one thread can play both. */
function tls_pair(int $server_ctx, int $client_ctx): array {
    $ends = [];
    foreach (array_combine([$server_ctx, $client_ctx], pair(false)) as $ctx => $fd) {
        $ends[] = $ssl = rockets_SSL_new($ctx);
        rockets_SSL_set_fd($ssl, $fd);
    }
    return $ends;
}
function wants(int $ssl): bool {
    return in_array(rockets_SSL_get_error($ssl), [ROCKETS_SSL_ERROR_WANT_READ, ROCKETS_SSL_ERROR_WANT_WRITE]);
}
/* Returns "ok", or what the two ends say about the failure. */
function handshake(int $server, int $client, string $host = 'localhost'): string {
    $result = ['server' => null, 'client' => null];
    for ($i = 0; $i < 10000 && in_array(null, $result, true); $i++) {
        foreach (['server' => $server, 'client' => $client] as $name => $ssl) {
            if ($result[$name] === null) {
                $done = $name === 'server' ? rockets_SSL_accept($ssl) : rockets_SSL_connect($ssl, $host);
                if ($done === 0) {
                    $result[$name] = 'ok';
                } elseif (!wants($ssl)) {
                    $result[$name] = rockets_SSL_error();
                }
            }
        }
        if ($i > 100) usleep(100);
    }
    return $result === ['server' => 'ok', 'client' => 'ok'] ? 'ok' : "server: $result[server], client: $result[client]";
}
/* Sends through one end and receives from the other. */
function transfer(int $from, int $to, string $data): string {
    $received = '';
    for ($sent = 0; strlen($received) < strlen($data);) {
        if ($sent < strlen($data)) {
            $n = rockets_SSL_write($from, substr($data, $sent));
            if ($n > 0) {
                $sent += $n;
            } elseif (!wants($from)) {
                die('write: ' . rockets_SSL_error() . "\n");
            }
        }
        while (is_string($part = rockets_SSL_read($to)) && $part !== '') $received .= $part;
        if ($part === '' || !wants($to)) {
            die('read: ' . rockets_SSL_error() . "\n");
        }
    }
    return $received;
}
/* Tries for up to two seconds, because what one end sends does not reach the other at once. */
function read_wait(int $ssl): string|int {
    for ($i = 0; ($data = rockets_SSL_read($ssl)) === -1 && wants($ssl) && $i < 2000; $i++) usleep(1000);
    return $data;
}
