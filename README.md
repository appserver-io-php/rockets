# rockets

Sockets and TLS for PHP, as close to the operating system as possible.

- **A socket is an `int`**, its file descriptor. No resource, no object, no hidden buffer. Any thread can use it, so many
  threads can wait for connections on the same port.
- **More work per system call:** pollers that stay fast with many connections (epoll, kqueue), files that never pass
  through PHP, header and body in one call.
- **TLS 1.3 and 1.2** with OpenSSL 3 and 4: post-quantum key exchange by default, session resumption, SNI, ALPN, client
  certificates, blocking or not, shared by all threads.
- **Nothing in the way:** functions behave like the system calls of the same name, report failures with `-1`, and never
  print warnings.

| Compared with what PHP has | Linux | macOS |
|---|---:|---:|
| Waiting for one of 450 connections, instead of `socket_select()` | 13 times as fast | 2.4 times as fast |
| Sending a file of 1 MB, instead of reading and sending it | 20 to 30 % of the CPU time | about 90 % |
| TLS handshake, instead of a stream | about 40 % of the CPU time | about 45 % |
| Sending with TLS, instead of a stream | about 80 % of the CPU time | about 60 % |
| A single `send` or `recv`, instead of the extension sockets | the same | the same |

[docs/performance.md](docs/performance.md) has all numbers, explains them, and says where there is nothing to gain.

## Example

```php
$server = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
rockets_setsockopt($server, SOL_SOCKET, SO_REUSEADDR, 1);
if (rockets_bind($server, '127.0.0.1', 5556) < 0 || rockets_listen($server) < 0) {
    exit(socket_strerror(rockets_errno()) . "\n");
}

$client = rockets_accept($server);
$request = rockets_recv($client, 8192);
rockets_send($client, "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 8\r\n\r\nrockets\n");
rockets_close($client);
```

The same with TLS:

```php
$ctx = rockets_SSL_CTX_new();
if (rockets_SSL_CTX_use_certificate_file($ctx, 'server.crt') < 0
 || rockets_SSL_CTX_use_PrivateKey_file($ctx, 'server.key') < 0) {
    exit(rockets_SSL_error() . "\n");
}

$client = rockets_accept($server);
$ssl = rockets_SSL_new($ctx);
rockets_SSL_set_fd($ssl, $client);
if (rockets_SSL_accept($ssl) === 0) {
    $request = rockets_SSL_read($ssl);
    rockets_SSL_write($ssl, "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 8\r\n\r\nrockets\n");
    rockets_SSL_shutdown($ssl);
}
rockets_SSL_free($ssl);
rockets_close($client);
```

Two complete servers, both need [fhreads](https://github.com/appserver-io-php/fhreads):

- [`examples/rockets.php`](examples/rockets.php): 16 threads, that accept connections from the same socket
- [`examples/https.php`](examples/https.php): HTTPS, every thread serves many open connections with a poller

## Installation

| | Needed | Tested |
|---|---|---|
| PHP | 8.x, 64 bit for TLS | 8.3 (without thread safety), 8.5, 8.6 |
| System | epoll or kqueue | Linux and macOS on ARM |
| OpenSSL, for TLS only | 3.0 or later | 3.0, 3.5, 3.6, 4.1 |
| Extension sockets | for its constants (`AF_INET`, `SO_REUSEADDR`, ...) | |
| Threads | PHP with `--enable-zts` | with fhreads |

```sh
cd src
phpize
./configure --enable-rockets      # --disable-rockets-ssl builds it without TLS and OpenSSL
make
make test
make install
echo 'extension=rockets' >> php.ini
```

`pkg-config` finds OpenSSL. If there are several versions, `PKG_CONFIG_PATH` selects one. If PHP has the extension openssl
built in, use the same version for both.

## Documentation

- [docs/api.md](docs/api.md): all functions for sockets, files and pollers
- [docs/tls.md](docs/tls.md): TLS, from a certificate to host names and client certificates
- [docs/performance.md](docs/performance.md): measurements, and how to write a fast server
- [src/rockets.stub.php](src/rockets.stub.php): every function and constant with its signature, also for IDEs
- [CHANGELOG.md](CHANGELOG.md)

The comments in `src/php_rockets.h` and at the top of each `.c` file explain how it works inside. `src/rockets_arginfo.h` is
generated from the stub file: `php php-src/build/gen_stub.php src/rockets.stub.php`.

## License

PHP License 3.01, see [src/LICENSE](src/LICENSE).
