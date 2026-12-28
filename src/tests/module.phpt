--TEST--
name, version, functions and signatures
--EXTENSIONS--
sockets
rockets
--FILE--
<?php
$r = new ReflectionExtension('rockets');
echo $r->getName(), ' ', preg_match('/^\d+\.\d+\.\d+$/', $r->getVersion()), "\n";
foreach ($r->getFunctions() as $f) {
    if (str_starts_with($f->getName(), 'rockets_SSL_')) continue; // can be missing
    echo $f->getName(), '(', implode(', ', array_map(fn($p) => $p->getType() . ' $' . $p->getName()
        . ($p->isDefaultValueAvailable() ? ' = ' . json_encode($p->getDefaultValue()) : ''), $f->getParameters())), '): ', $f->getReturnType(), "\n";
}
var_dump(rockets_test());
?>
--EXPECT--
rockets 1
rockets_test(): int
rockets_errno(): int
rockets_socket(int $domain, int $type, int $protocol = 0): int
rockets_bind(int $fd, string $ip, int $port, int $family = 2): int
rockets_listen(int $fd, int $backlog = 128): int
rockets_accept(int $fd, bool $blocking = true): int
rockets_connect(int $fd, string $ip, int $port, int $family = 2): int
rockets_getsockname(int $fd): array|int
rockets_getpeername(int $fd): array|int
rockets_close(int $fd): int
rockets_shutdown(int $fd, int $how = 2): int
rockets_set_blocking(int $fd, bool $blocking): int
rockets_setsockopt(int $fd, int $level, int $option, int $value): int
rockets_getsockopt(int $fd, int $level, int $option): int
rockets_recv(int $fd, int $length = 128, int $flags = 0): string|int
rockets_send(int $fd, string $data, int $flags = 0): int
rockets_sendv(int $fd, array $parts, int $flags = 0): int
rockets_sendfile(int $fd, string $path, int $offset = 0, int $length = 0): int
rockets_poll_create(): int
rockets_poll_set(int $poll, int $fd, int $events): int
rockets_poll_wait(int $poll, int $timeout = -1, int $max = 256): array|int
int(1234)
