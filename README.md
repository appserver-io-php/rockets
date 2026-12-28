<?php ob_start(); ?>

![rockets: sockets and TLS for PHP, close to the kernel](docs/images/banner.svg)

![PHP 8](https://img.shields.io/badge/PHP-8.x-777BB4?logo=php&logoColor=white)
![TLS 1.3](https://img.shields.io/badge/TLS-1.3-1f883d)
![Post-quantum key exchange](https://img.shields.io/badge/key_exchange-post--quantum-6a4ce2)
![Linux and macOS](https://img.shields.io/badge/runs_on-Linux_and_macOS-444)
[![PHP License](https://img.shields.io/badge/license-PHP_3.01-257de0)](src/LICENSE)

**rockets** gives PHP the sockets of the operating system, without anything in between. A socket is an `int`. Thousands of them fit into
one poller. TLS is built in, with post-quantum key exchange by default.

[Countdown](#countdown) · [This README is a web server](#this-readme-is-a-web-server) · [Performance](#performance) ·
[TLS](#tls) · [Threads](#one-port-many-threads) · [Installation](#installation) · [Documentation](#documentation)

## Countdown

**3** Install Docker, if you do not have it.\
**2** Run this:

```sh
docker build -t rockets https://github.com/appserver-io-php/rockets.git
docker run --rm --init -p 5556:5556 rockets
```

**1** Open <http://localhost:5556/>.

Lift-off. What you see there is this file, and it has been sent by this file:

## This README is a web server

Not a figure of speech: `php README.md` starts it. PHP runs the code in the next block, which serves any number of connections with a
poller, and hands the file to the kernel without ever loading it.

```php
<?php
ob_end_clean(); // the text above

$server = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
rockets_setsockopt($server, SOL_SOCKET, SO_REUSEADDR, 1);
if (rockets_bind($server, $argv[1] ?? '127.0.0.1', $argv[2] ?? 5556) < 0
 || rockets_listen($server) < 0) {
    exit(socket_strerror(rockets_errno()) . "\n");
}
rockets_set_blocking($server, false);

$poll = rockets_poll_create();
rockets_poll_set($poll, $server, ROCKETS_POLL_IN);
echo 'http://localhost:', rockets_getsockname($server)[1], "/\n";

while (true) {
    foreach (rockets_poll_wait($poll) as $fd => $events) {
        if ($fd === $server) {
            rockets_poll_set($poll, rockets_accept($server), ROCKETS_POLL_IN);
            continue;
        }
        if (is_string($request = rockets_recv($fd, 8192)) && $request !== '') {
            rockets_send($fd, "HTTP/1.1 200 OK\r\nConnection: close\r\n"
                . "Content-Type: text/plain; charset=utf-8\r\n\r\n");
            rockets_sendfile($fd, __FILE__);
        }
        rockets_close($fd);
    }
}
?>
```

A test runs it, so it stays true: [`src/tests/readme.phpt`](src/tests/readme.phpt).

## Why rockets

| | |
|---|---|
| 🔢 **A socket is an `int`** | Its file descriptor. No resource, no object, no hidden buffer. Pass it to any thread. |
| 📡 **Pollers** | epoll and kqueue. On Linux as fast with 450 connections as with one, and no limit of 1023 descriptors. |
| 📦 **Files without a detour** | `rockets_sendfile()` sends them, and PHP never sees a byte. With TLS too. |
| 🔐 **TLS 1.3 and 1.2** | Resumption, SNI, ALPN, client certificates, blocking or not, one context for all threads. |
| ⚛️ **Ready for quantum computers** | X25519MLKEM768 by default with OpenSSL 3.5 or later, certificates with ML-DSA. |
| 🤫 **No surprises** | Functions behave like the system calls of the same name, return `-1` for failures, and never print warnings. |

## Performance

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/poller-dark.svg">
  <img alt="Waiting for a byte from one of 450 connections on Linux: 34 microseconds with socket_select(), 2.6 with rockets_poll_wait()" src="docs/images/poller-light.svg">
</picture>

| Compared with what PHP has | Linux | macOS |
|---|---:|---:|
| Waiting for one of 450 connections, instead of `socket_select()` | **13 times as fast** | 2.4 times as fast |
| Sending a file of 1 MB, instead of reading and sending it | **20 to 30 %** of the CPU time | about 90 % |
| TLS handshake, instead of a stream | **about 40 %** of the CPU time | about 45 % |
| Sending with TLS, instead of a stream | about 80 % of the CPU time | **about 60 %** |
| A single `send` or `recv`, instead of the extension sockets | the same | the same |

The last row is no mistake. The time of a single call is spent in the kernel, and no extension can change that. Programs become faster with
fewer and better calls. [docs/performance.md](docs/performance.md) has all numbers and the recipe for a fast server, and
`php bench/bench.php` measures your own computer.

## TLS

One context at the start:

```php
$ctx = rockets_SSL_CTX_new();
if (rockets_SSL_CTX_use_certificate_file($ctx, 'fullchain.pem') < 0
 || rockets_SSL_CTX_use_PrivateKey_file($ctx, 'privkey.pem') < 0) {
    exit(rockets_SSL_error() . "\n");
}
```

And then for every connection:

```php
$ssl = rockets_SSL_new($ctx);
rockets_SSL_set_fd($ssl, $fd);
if (rockets_SSL_accept($ssl) === 0) {
    $request = rockets_SSL_read($ssl);
    rockets_SSL_write($ssl, "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nrockets\n");
    rockets_SSL_shutdown($ssl);
}
rockets_SSL_free($ssl);
rockets_close($fd);
```

Clients check certificate and host name, unless you switch it off explicitly. [docs/tls.md](docs/tls.md) has the rest, including how to
insist on post-quantum key exchange.

## One port, many threads

A descriptor is only a number, so all threads can accept connections from the same socket. Each one keeps its own connections in its own
poller. There is nothing to share, and nothing to lock. A TLS context can be used by all of them.

```mermaid
flowchart LR
    C(["clients"]) --> L["listening socket<br/>one int"]
    L --> T1["thread 1<br/>poller"]
    L --> T2["thread 2<br/>poller"]
    L --> T3["thread n<br/>poller"]
    T1 --> A["its connections"]
    T2 --> B["its connections"]
    T3 --> D["its connections"]
```

[`examples/https.php`](examples/https.php) is such a server for HTTPS with keep-alive, [`examples/rockets.php`](examples/rockets.php) the
smallest one with threads. Both need [fhreads](https://github.com/appserver-io-php/fhreads). Without threads rockets works too, as above.

## Installation

```sh
git clone https://github.com/appserver-io-php/rockets.git
cd rockets/src
phpize
./configure --enable-rockets      # --disable-rockets-ssl builds it without TLS and OpenSSL
make
make test
make install                      # then add extension=rockets to php.ini
```

| | Needed | Tested |
|---|---|---|
| PHP | 8.x, 64 bit for TLS | 8.3 and 8.5 without thread safety, 8.6 with it |
| System | epoll or kqueue | Linux and macOS on ARM |
| OpenSSL, for TLS only | 3.0 or later | 3.0, 3.5, 3.6, 4.1 |
| Extension sockets | for its constants (`AF_INET`, `SO_REUSEADDR`, ...) | |

`pkg-config` finds OpenSSL. If there are several versions, `PKG_CONFIG_PATH` selects one. If PHP has the extension openssl built in, use the
same version for both.

## When not to use it

- **You call one web service now and then.** Use curl or streams.
- **You need Windows.** There is neither epoll nor kqueue.
- **You want a framework.** rockets gives you system calls. HTTP, timeouts for slow clients and everything else is up to you.

## Documentation

| | |
|---|---|
| [docs/api.md](docs/api.md) | All functions for sockets, files and pollers |
| [docs/tls.md](docs/tls.md) | TLS, from a certificate to host names, client certificates and post-quantum cryptography |
| [docs/performance.md](docs/performance.md) | Measurements, and how to write a fast server |
| [src/rockets.stub.php](src/rockets.stub.php) | Every function and constant with its signature, also for IDEs |
| [CHANGELOG.md](CHANGELOG.md) | What is new |

<details>
<summary>For those who want to change rockets</summary>

The comments in `src/php_rockets.h` and at the top of each `.c` file explain how it works inside. `src/rockets_arginfo.h` is generated from
the stub file: `php php-src/build/gen_stub.php src/rockets.stub.php`. The first line of this file hides everything above the server from
the terminal. GitHub does not show it.

</details>

## License

PHP License 3.01, see [src/LICENSE](src/LICENSE).
