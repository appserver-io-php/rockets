# Performance

## In short

A single `rockets_send()` is **not** faster than `socket_send()`. PHP needs about 20 nanoseconds to get to either of them, the system
call behind it a thousand and more. A program becomes faster if it needs fewer system calls, or better ones. That is where rockets differs:

1. A **poller** instead of `socket_select()`, as soon as there are more than a few connections.
2. **`rockets_sendfile()`** for files, above all on Linux.
3. **One call for header and body** instead of two.
4. **TLS**: one context for all connections, instead of loading the certificate for each of them.

## Measurements

Made with [`bench/bench.php`](../bench/bench.php) on an Apple M3 Max. Linux ran in a virtual machine on the same computer (Docker, PHP 8.3
without thread safety, OpenSSL 3.5), macOS directly (PHP 8.6 with thread safety, OpenSSL 3.6). So do not compare the two systems with each
other, only the columns within one of them. All connections go through the loopback interface: the numbers show what the functions cost,
a real network adds its own time to all of them. Two runs differ by 5 to 10 %, smaller differences mean nothing.

### Single calls: no difference

Microseconds, less is better.

| | Linux sockets | Linux rockets | macOS sockets | macOS rockets |
|---|---:|---:|---:|---:|
| read an option | 0.20 | 0.19 | 0.29 | 0.28 |
| send and receive 64 bytes | 2.3 | 2.3 | 8.8 | 9.1 |
| send and receive 16 KB | 2.9 | 2.9 | 14.2 | 14.9 |
| connect, accept, close | 9.8 | 10.1 | 40.8 | 41.9 |

### Waiting for one of many connections

Microseconds from sending one byte to having received it.

| Open connections | Linux `socket_select` | Linux poller | macOS `socket_select` | macOS poller |
|---:|---:|---:|---:|---:|
| 1 | 2.7 | 3.0 | 11.2 | 10.0 |
| 10 | 3.0 | 2.5 | 12.6 | 11.3 |
| 100 | 8.5 | 2.6 | 18.5 | 12.0 |
| 450 | 34.0 | 2.6 | 40.6 | 16.8 |

`select()` gets the whole list with every call, and looks at each connection. A poller keeps the list in the kernel. Besides, `select()`
cannot handle descriptors above 1023 at all, a poller has no such limit.

### Files

CPU time of the server in microseconds, compared with `file_get_contents()` and `rockets_send()`.

| Size | Linux read and send | Linux `rockets_sendfile` | macOS read and send | macOS `rockets_sendfile` |
|---:|---:|---:|---:|---:|
| 10 KB | 5.7 | 3.8 | 39 | 40 |
| 100 KB | 13.4 | 5.8 | 58 | 51 |
| 1 MB | 84 | 15 to 25 | 223 | 207 |
| 20 MB | 5,000 | 240 to 480 | 6,800 | 4,000 |

The file also needs no memory in PHP.

### Header and body

Microseconds for sending 200 bytes of header with a body, and receiving both.

| Body | Linux two sends | Linux one string | Linux `rockets_sendv` | macOS two sends | macOS one string | macOS `rockets_sendv` |
|---:|---:|---:|---:|---:|---:|---:|
| 1 KB | 3.4 | 2.3 | 2.3 | 12.1 | 9.8 | 10.1 |
| 16 KB | 4.1 | 3.2 | 2.9 | 14.7 | 12.9 | 12.5 |
| 128 KB | 11.6 | 14.4 | 10.4 | 37.8 | 39.2 | 37.1 |

For small answers it is good enough to join the strings. `rockets_sendv()` pays off when the body is large.

### TLS

Compared with streams (`stream_socket_enable_crypto()`), TLS 1.3 with AES-256-GCM, X25519MLKEM768 and a certificate with P-256.

| | Linux streams | Linux rockets | macOS streams | macOS rockets |
|---|---:|---:|---:|---:|
| Handshake, CPU time of the server in microseconds | 610 to 710 | 250 | 650 | 290 |
| Sending, CPU time per GB in milliseconds | 307 | 248 | 714 | 413 |
| Receiving, CPU time per GB in milliseconds | 317 | 289 | 396 | 350 |

- **Handshakes** are faster because streams create a new context for every connection, and read certificate and key from the file each time.
  What is left is almost only cryptography.
- **Resumed handshakes** are hardly cheaper here (280 instead of 290 on macOS). Keys are still exchanged, only the signature is saved, and
  that of P-256 is fast. It is slower with an RSA certificate, so resumption should be worth more there, and so should a certificate with P-256
  instead.
- **Post-quantum key exchange** (X25519MLKEM768 instead of X25519) needs about 25 % more instructions per handshake. A certificate with ML-DSA-65
  makes the handshake two to three times as expensive. Neither changes anything for the data after it.
- **Sending** on macOS profits from collecting four records of 16 KB for one system call. On Linux that was slower than sending each of
  them, so rockets does not do it there.
- **Receiving** is close, almost all of the time is decryption and copying.

### What did not help

Tried, measured, and left out: larger buffers for reading with TLS (no difference), collecting data on Linux (5 % slower).

## How to write a fast server

- **Share the listening socket.** Create it once, and let all threads accept from it.
- **Let each thread have its own poller** and keep the connections it has accepted. Then there is nothing to share, and nothing to lock.
  [`examples/https.php`](../examples/https.php) works like that.
- **Keep connections open.** On macOS connect, accept and close cost as much as four round trips, and TLS adds a handshake.
- **Set `TCP_NODELAY`** on connections, and send an answer with one call. Without it the system can hold back small packets.
- **Read as much as you can** with one call: `rockets_recv($fd, 65536)`. Up to 16 KB the length costs nothing, however little arrives.
- **Create one TLS context** at the start, not one per connection.

## Measure it yourself

```sh
php bench/bench.php              # everything, about a minute
php bench/bench.php poll tls     # some of: calls parts files poll tls
```

Switch Xdebug off. The group `poll` needs up to 1000 descriptors, `ulimit -n 4096` allows them.
