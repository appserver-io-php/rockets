# TLS

The functions are named after those of OpenSSL and do the same, with safe defaults and without its traps.

- A **context** holds certificate, key and settings. One is enough for all connections and all threads.
- A **connection** connects a context with a socket.

Both are integers, but no descriptors: end them with `rockets_SSL_CTX_free()` and `rockets_SSL_free()`. The socket is still yours, and
has to be closed as before.

## Server

```php
$ctx = rockets_SSL_CTX_new();
if (rockets_SSL_CTX_use_certificate_file($ctx, 'fullchain.pem') < 0
 || rockets_SSL_CTX_use_PrivateKey_file($ctx, 'privkey.pem') < 0) {
    exit(rockets_SSL_error() . "\n");
}

$fd = rockets_accept($server);
rockets_setsockopt($fd, SOL_TCP, TCP_NODELAY, 1);
rockets_setsockopt($fd, SOL_SOCKET, SO_RCVTIMEO, 5000); // for clients that never say anything
$ssl = rockets_SSL_new($ctx);
rockets_SSL_set_fd($ssl, $fd);
if (rockets_SSL_accept($ssl) === 0) {
    $request = rockets_SSL_read($ssl);
    rockets_SSL_write($ssl, $response);
    rockets_SSL_shutdown($ssl);
}
rockets_SSL_free($ssl);
rockets_close($fd);
```

The file of the certificate starts with the certificate of the server, followed by those of the intermediate authorities. Let's
Encrypt calls it `fullchain.pem`. Keys with a password are refused.

## Client

```php
$ctx = rockets_SSL_CTX_new();
rockets_SSL_CTX_load_verify_locations($ctx);

$fd = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
rockets_connect($fd, gethostbyname('example.com'), 443);
$ssl = rockets_SSL_new($ctx);
rockets_SSL_set_fd($ssl, $fd);
if (rockets_SSL_connect($ssl, 'example.com') < 0) {
    exit(rockets_SSL_error() . "\n"); // for example "certificate verify failed: hostname mismatch"
}
```

A client **always checks** whether the certificate is valid, comes from an accepted authority and belongs to the name. Without
`rockets_SSL_CTX_load_verify_locations()` it accepts no authority, so every connection fails. Without a path the function takes the
authorities of the system, or more precisely those of the installed OpenSSL. Only
`rockets_SSL_CTX_set_verify($ctx, ROCKETS_SSL_VERIFY_NONE)` switches the check off.

## What you get without any settings

| | |
|---|---|
| Versions | 1.3 and 1.2, nothing older |
| Key exchange | what OpenSSL prefers; since 3.5 that is X25519MLKEM768, see [Post-quantum cryptography](#post-quantum-cryptography) |
| Ciphers | what OpenSSL prefers, but ChaCha20 for clients that ask for it because they have no hardware for AES |
| Renegotiation | refused |
| Resumption | with tickets. The server stores nothing, so there is no lock between threads. The keys belong to the context: a new context means new handshakes. Clients made with rockets do not resume sessions yet |
| Memory | an idle connection needs about 35 KB, its buffers are only there while they are used |

## All functions

Unless stated otherwise they return 0, or `-1` if they fail.

| Context | |
|---|---|
| `rockets_SSL_CTX_new()` | returns the context |
| `rockets_SSL_CTX_free(int $ctx)` | connections that use it can go on |
| `rockets_SSL_CTX_use_certificate_file(int $ctx, string $path)` | PEM |
| `rockets_SSL_CTX_use_PrivateKey_file(int $ctx, string $path)` | PEM; load the certificate first |
| `rockets_SSL_CTX_set_min_proto_version(int $ctx, int $version)` | `ROCKETS_TLS1_2` or `ROCKETS_TLS1_3` |
| `rockets_SSL_CTX_set_groups(int $ctx, string $groups)` | groups for the key exchange, separated by colons |
| `rockets_SSL_CTX_set_options(int $ctx, int $options)` | `ROCKETS_SSL_OP_NO_TICKET` (no resumption), `ROCKETS_SSL_OP_ENABLE_KTLS` (see below) or any `SSL_OP_*` of OpenSSL as a number; returns all options that are on |
| `rockets_SSL_CTX_set_alpn_protos(int $ctx, array $protocols)` | see below |
| `rockets_SSL_CTX_add_host(int $ctx, string $name, int $host_ctx)` | see below |
| `rockets_SSL_CTX_load_verify_locations(int $ctx, ?string $path = null)` | accepted authorities, PEM |
| `rockets_SSL_CTX_set_verify(int $ctx, int $mode)` | see below |

| Connection | |
|---|---|
| `rockets_SSL_new(int $ctx)` | returns the connection |
| `rockets_SSL_free(int $ssl)` | does not close the socket |
| `rockets_SSL_set_fd(int $ssl, int $fd)` | |
| `rockets_SSL_accept(int $ssl)` | handshake of the server |
| `rockets_SSL_connect(int $ssl, string $host)` | handshake of the client |
| `rockets_SSL_read(int $ssl, int $length = 16384)` | string, never more than 16384 bytes; empty if the peer has ended the connection properly |
| `rockets_SSL_write(int $ssl, string $data)` | number of bytes sent |
| `rockets_SSL_sendfile(int $ssl, string $path, int $offset = 0, int $length = 0)` | number of bytes sent |
| `rockets_SSL_has_pending(int $ssl)` | whether data has already been read from the socket |
| `rockets_SSL_shutdown(int $ssl)` | says that nothing will follow, does not wait for the peer |
| `rockets_SSL_get_error(int $ssl)` | `ROCKETS_SSL_ERROR_*` of the last operation |
| `rockets_SSL_get_info(int $ssl)` | array with `version`, `cipher`, `group`, `alpn`, `host`, `resumed`; `group` is empty before OpenSSL 3.2 |
| `rockets_SSL_error()` | text for the last failure of any of these functions in this thread |

**A context cannot be changed any more** as soon as a connection, or another context, uses it. To replace a certificate, create a new
context and use it for new connections.

## Post-quantum cryptography

There are two separate questions.

**Key exchange: on by default** with OpenSSL 3.5 or later. It protects against somebody who records connections today to decrypt them with
a quantum computer later. X25519MLKEM768 combines a classic and a post-quantum method, an attacker has to break both. Clients that do not
know it get X25519 instead. `rockets_SSL_get_info($ssl)['group']` tells what has been used.

If you control all clients you can insist on it. TLS 1.2 has to be off, because it has no post-quantum key exchange:

```php
rockets_SSL_CTX_set_min_proto_version($ctx, ROCKETS_TLS1_3);
if (rockets_SSL_CTX_set_groups($ctx, 'X25519MLKEM768') < 0) {
    exit("OpenSSL 3.5 is needed\n");
}
```

**Certificates: possible, but only between your own programs** for now. Certificates with ML-DSA work like all others, and need OpenSSL 3.5
on both sides:

```sh
openssl req -x509 -newkey ML-DSA-65 -nodes -subj /CN=localhost -addext subjectAltName=DNS:localhost -keyout server.key -out server.crt
```

As of December 2026 browsers do not accept them on public websites. It is less urgent too: a signature only has to be safe at the moment of
the connection, recording it is of no use later.

## Protocols (ALPN)

```php
rockets_SSL_CTX_set_alpn_protos($ctx, ['h2', 'http/1.1']); // the preferred one first
$protocol = rockets_SSL_get_info($ssl)['alpn'];            // after the handshake
```

A client that does not offer any protocol is accepted, one that only offers others is refused.

## Several host names (SNI)

```php
$shop = rockets_SSL_CTX_new();
rockets_SSL_CTX_use_certificate_file($shop, 'shop.pem');
rockets_SSL_CTX_use_PrivateKey_file($shop, 'shop.key');
rockets_SSL_CTX_add_host($ctx, 'shop.example', $shop);
rockets_SSL_CTX_add_host($ctx, '*.shop.example', $shop);
```

A connection still starts with `$ctx`. Only certificate and key come from the context of the host, all settings from `$ctx`. An exact
name wins against a wildcard, and `*` stands for exactly one label. Unknown names get the certificate of `$ctx`.

## Client certificates

```php
rockets_SSL_CTX_load_verify_locations($ctx, 'our-authority.pem');
rockets_SSL_CTX_set_verify($ctx, ROCKETS_SSL_VERIFY_PEER | ROCKETS_SSL_VERIFY_FAIL_IF_NO_PEER_CERT);
```

`rockets_SSL_accept()` then fails for everybody without a certificate of this authority. In TLS 1.3 the client learns that only when
it reads: its own handshake is already complete.

## Sockets that do not block, and timeouts

If a function returns `-1`, ask why:

| `rockets_SSL_get_error()` | |
|---|---|
| `ROCKETS_SSL_ERROR_WANT_READ` | call it again when the socket can be read |
| `ROCKETS_SSL_ERROR_WANT_WRITE` | call it again when the socket can be written |
| `ROCKETS_SSL_ERROR_SSL` | failed: a certificate has been refused, or the peer does not follow the protocol |
| `ROCKETS_SSL_ERROR_SYSCALL` | failed: a system call, see `rockets_errno()` |

`rockets_SSL_error()` tells the reason of a failure as text. `ROCKETS_SSL_ERROR_NONE` means that the last operation was successful,
`ROCKETS_SSL_ERROR_ZERO_RETURN` that `rockets_SSL_read()` has returned an empty string because the peer has ended the connection.


- Every function can want both. A handshake writes too, for example.
- `rockets_SSL_write()` and `rockets_SSL_sendfile()` can return less than everything. Continue with **exactly the rest**: part of it may
  already be encrypted and wait inside, those bytes are not sent twice.
- **Before you wait for a poller**, read until `ROCKETS_SSL_ERROR_WANT_READ`, or ask `rockets_SSL_has_pending()`. The poller only sees the
  socket, not what OpenSSL has already taken from it.

[`examples/https.php`](../examples/https.php) shows all of that.

## Threads

- All threads can use the same context at the same time.
- A connection can move from thread to thread, but only one can use it at a time. The second one gets an `Error`, because waiting could
  take forever: the first one may be waiting for the network.
- A handle that has been freed throws a `ValueError`, even if its place has been taken by another connection.

## Security

- A connection that breaks without a proper end is a failure (`unexpected eof while reading`), not the end of the data. Otherwise
  somebody could cut off an answer without being noticed. An empty string always means that the peer has said "this was all".
- After a fatal error a connection refuses all further operations.
- 0-RTT is not supported, because an attacker can repeat such requests.
- Not supported either: OCSP stapling, certificate revocation lists, Encrypted Client Hello, keys in memory instead of files.

## Encryption by the kernel (kTLS)

`rockets_SSL_CTX_set_options($ctx, ROCKETS_SSL_OP_ENABLE_KTLS)` lets Linux encrypt, if the module `tls` is loaded and OpenSSL has been
built for it. If one of them is missing everything works as usual, that is tested. **Whether it is faster has not been measured**, there
was no such kernel at hand. `rockets_SSL_sendfile()` still reads the file into memory.
