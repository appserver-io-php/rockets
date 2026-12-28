# Sockets, files and pollers

The functions for TLS are in [tls.md](tls.md).

## Rules for all functions

- **Failures:** if a system call fails, the function returns `-1`. `rockets_errno()` says why, `socket_strerror()` turns that
  into text. The number belongs to the thread and stays until the next failure.
- **Wrong arguments:** what can never work throws a `ValueError` or `TypeError`, for example a port of 70000 or a host name instead
  of an IP address.
- **Descriptors:** nobody closes a descriptor for you, not even the end of a request. The system gives the number of a closed
  descriptor to the next file or socket, so no other thread may still use it.
- **Programs** started by PHP do not inherit the descriptors.

`rockets_test()` always returns 1234 and only shows that the extension is there.

## Connections

| Function | Returns |
|---|---|
| `rockets_socket(int $domain, int $type, int $protocol = 0)` | descriptor |
| `rockets_bind(int $fd, string $ip, int $port, int $family = AF_INET)` | 0 |
| `rockets_listen(int $fd, int $backlog = 128)` | 0 |
| `rockets_accept(int $fd, bool $blocking = true)` | descriptor of the connection |
| `rockets_connect(int $fd, string $ip, int $port, int $family = AF_INET)` | 0 |
| `rockets_getsockname(int $fd)` | own address, `[ip, port]` |
| `rockets_getpeername(int $fd)` | address of the peer, `[ip, port]` |
| `rockets_shutdown(int $fd, int $how = 2)` | 0 |
| `rockets_close(int $fd)` | 0 |

- Addresses are IP addresses. For IPv6 pass `AF_INET6`, for all interfaces `0.0.0.0` or `::`.
- Port 0 lets the system choose, `rockets_getsockname()` tells the result.
- `rockets_shutdown()` ends one direction: 0 for receiving, 1 for sending, 2 for both. The peer then reads an empty string,
  and can still answer after a `1`.

## Options and waiting

| Function | Returns |
|---|---|
| `rockets_set_blocking(int $fd, bool $blocking)` | 0 |
| `rockets_setsockopt(int $fd, int $level, int $option, int $value)` | 0 |
| `rockets_getsockopt(int $fd, int $level, int $option)` | value |

- **Blocking** is the default: a function waits until it can do something. Otherwise it fails with `SOCKET_EAGAIN` instead of
  waiting.
- **Mode of a connection:** only `$blocking` of `rockets_accept()` counts, not the mode of the listening socket. That is the same
  on all systems.
- **Timeouts:** `SO_RCVTIMEO` and `SO_SNDTIMEO` take milliseconds, 0 means no limit. When the time is over the function fails with
  `SOCKET_EAGAIN` too.
- Other options that are a structure, like `SO_LINGER`, are not supported.

```php
rockets_setsockopt($fd, SOL_SOCKET, SO_RCVTIMEO, 5000);
$data = rockets_recv($fd, 8192);
if ($data === -1 && rockets_errno() === SOCKET_EAGAIN) {
    // nothing for five seconds
}
```

## Transfer

| Function | Returns |
|---|---|
| `rockets_recv(int $fd, int $length = 128, int $flags = 0)` | string with 1 to `$length` bytes, empty if the peer has closed the connection |
| `rockets_send(int $fd, string $data, int $flags = 0)` | number of bytes sent |
| `rockets_sendv(int $fd, array $parts, int $flags = 0)` | number of bytes sent, of all parts together |
| `rockets_sendfile(int $fd, string $path, int $offset = 0, int $length = 0)` | number of bytes sent, 0 at the end of the file |

- TCP has no messages. One `rockets_send()` can arrive in several pieces, several can arrive as one.
- **Sending can be incomplete.** With sockets that do not block, or have a timeout, the number of bytes can be less than there are. Send
  the rest when the socket can be written again. `rockets_sendfile()` can also stop earlier in other cases, so always use a loop:

```php
$size = filesize($path);
for ($sent = 0; $sent < $size; $sent += $n) {
    if (($n = rockets_sendfile($fd, $path, $sent)) <= 0) {
        break; // failed, or the file has become shorter
    }
}
```

- `rockets_sendv()` sends up to 1024 parts that are not empty. More are left over, the number of bytes shows it.
- `rockets_sendfile()` respects `open_basedir`, and takes regular files only.
- Sending to a closed connection returns `-1`, it does not end the process.

## Pollers

A poller watches any number of descriptors and tells which of them are ready. It uses epoll on Linux, kqueue on macOS and the BSDs.

| Function | Returns |
|---|---|
| `rockets_poll_create()` | descriptor of the poller |
| `rockets_poll_set(int $poll, int $fd, int $events)` | 0 |
| `rockets_poll_wait(int $poll, int $timeout = -1, int $max = 256)` | `[descriptor => events]`, empty after the timeout (milliseconds) |

| Constant | |
|---|---|
| `ROCKETS_POLL_IN` | can be read, or somebody waits to be accepted |
| `ROCKETS_POLL_OUT` | can be written |
| `ROCKETS_POLL_HUP` | the peer has closed the connection, or it is broken; only reported |
| `ROCKETS_POLL_ONESHOT` | report once, to one thread, then be silent until the next `rockets_poll_set()` |
| `ROCKETS_POLL_EDGE` | report only when something new happens |

```php
$poll = rockets_poll_create();
rockets_set_blocking($server, false);
rockets_poll_set($poll, $server, ROCKETS_POLL_IN);
while (true) {
    foreach (rockets_poll_wait($poll) as $fd => $events) {
        if ($fd === $server) {
            while (($client = rockets_accept($server, false)) >= 0) {
                rockets_poll_set($poll, $client, ROCKETS_POLL_IN);
            }
        } elseif (is_string($data = rockets_recv($fd, 8192)) && $data !== '') {
            rockets_send($fd, $data);
        } elseif ($data === '' || rockets_errno() !== SOCKET_EAGAIN) {
            rockets_close($fd); // the poller forgets it
        }
    }
}
```

- `rockets_poll_set()` replaces what was set before, `0` stops watching.
- `ROCKETS_POLL_HUP` can come together with `ROCKETS_POLL_IN`. Read first, there can be data left.
- **Several threads** can wait for the same poller. Use `ROCKETS_POLL_ONESHOT` then, otherwise two of them can get the same
  descriptor. It works with one direction at a time.
- If a thread gets a signal while it waits, `rockets_poll_wait()` returns `-1` with `SOCKET_EINTR`.
- A poller ends with `rockets_close()`. Do not use it in a child process after `pcntl_fork()`, create a new one.
