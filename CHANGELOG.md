# Version 1.0.0

## Bugfixes

* `rockets_bind()` never read the address, but the bytes of a pointer to it, and so listened on 0.0.0.0, i. e. on all interfaces
* `rockets_bind()` wrote numbers into variables that were too small for them
* An invalid address throws a `ValueError` instead of being treated as 0.0.0.0
* `rockets_recv()` wrote beyond its buffer if more than 8192 bytes were requested, and returned a string of length -1 for errors; it returns -1 now
* `rockets_send()` used 128 as default for the flags instead of 0
* `rockets_setsockopt()` set a random value instead of the given one
* `rockets_getsockopt()` returned a random value or crashed, and did not report errors
* Numbers beyond the range of an int are refused instead of being truncated, 4294967296 was descriptor 0
* Programs started by PHP do not inherit the descriptors anymore

## Features

* Compatibility with PHP 8, types for all parameters and return values
* TLS 1.2 and 1.3 with OpenSSL 3 and 4: the functions `rockets_SSL_*` have only been placeholders until now. Resumption, host names (SNI), protocols (ALPN), client certificates, sockets that do not block, use by several threads
* Post-quantum key exchange (X25519MLKEM768) by default with OpenSSL 3.5, `rockets_SSL_CTX_set_groups()` can enforce it; certificates with ML-DSA
* Pollers with epoll and kqueue: `rockets_poll_create()`, `rockets_poll_set()`, `rockets_poll_wait()`
* `rockets_sendfile()` sends files without copying them through PHP, `rockets_sendv()` several strings with one system call
* `rockets_connect()`, `rockets_shutdown()`, `rockets_getsockname()`, `rockets_getpeername()`, `rockets_set_blocking()`
* `rockets_errno()` tells why a function has failed
* `rockets_accept()` can return connections that do not block
* `rockets_setsockopt()` and `rockets_getsockopt()` support timeouts, `SO_RCVTIMEO` and `SO_SNDTIMEO`
* `rockets_bind()` supports IPv6
* Documentation, tests, a benchmark, and an example for an HTTPS server
* `README.md` is a web server that sends itself, and `Dockerfile` starts it
* Remove the build with Ant, the PECL package, the configuration for Windows and the setting `rockets.test`, that had no effect
