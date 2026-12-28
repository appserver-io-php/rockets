<?php

/**
 * All functions and constants of the extension rockets. IDEs can read this file, and
 * php-src/build/gen_stub.php creates rockets_arginfo.h from it.
 *
 * Unless stated otherwise a function returns -1 if it fails. rockets_errno() tells why, and
 * rockets_SSL_error() does for the functions rockets_SSL_*. Arguments that can never work
 * throw a ValueError.
 *
 * @generate-class-entries
 * @undocumentable
 */

/**
 * The descriptor can be read without blocking, or somebody waits to be accepted.
 * @var int
 * @cvalue ROCKETS_POLL_IN
 */
const ROCKETS_POLL_IN = UNKNOWN;
/**
 * The descriptor can be written without blocking.
 * @var int
 * @cvalue ROCKETS_POLL_OUT
 */
const ROCKETS_POLL_OUT = UNKNOWN;
/**
 * The peer has closed the connection or it is broken. Only reported, always watched.
 * @var int
 * @cvalue ROCKETS_POLL_HUP
 */
const ROCKETS_POLL_HUP = UNKNOWN;
/**
 * Report the descriptor once, to one thread, and then not again until the next rockets_poll_set().
 * @var int
 * @cvalue ROCKETS_POLL_ONESHOT
 */
const ROCKETS_POLL_ONESHOT = UNKNOWN;
/**
 * Report the descriptor only when something new happens, not as long as the state lasts.
 * @var int
 * @cvalue ROCKETS_POLL_EDGE
 */
const ROCKETS_POLL_EDGE = UNKNOWN;

#ifdef HAVE_ROCKETS_SSL
/**
 * @var int
 * @cvalue TLS1_2_VERSION
 */
const ROCKETS_TLS1_2 = UNKNOWN;
/**
 * @var int
 * @cvalue TLS1_3_VERSION
 */
const ROCKETS_TLS1_3 = UNKNOWN;
/**
 * Do not check the peer.
 * @var int
 * @cvalue SSL_VERIFY_NONE
 */
const ROCKETS_SSL_VERIFY_NONE = UNKNOWN;
/**
 * Client: check the server. Server: ask for a certificate and check it if there is one.
 * @var int
 * @cvalue SSL_VERIFY_PEER
 */
const ROCKETS_SSL_VERIFY_PEER = UNKNOWN;
/**
 * Server, together with ROCKETS_SSL_VERIFY_PEER: refuse clients without a certificate.
 * @var int
 * @cvalue SSL_VERIFY_FAIL_IF_NO_PEER_CERT
 */
const ROCKETS_SSL_VERIFY_FAIL_IF_NO_PEER_CERT = UNKNOWN;
/**
 * No session tickets, so every connection needs a full handshake.
 * @var int
 * @cvalue SSL_OP_NO_TICKET
 */
const ROCKETS_SSL_OP_NO_TICKET = UNKNOWN;
/**
 * Let the kernel encrypt (Linux with the module tls), if OpenSSL has been built with it.
 * @var int
 * @cvalue SSL_OP_ENABLE_KTLS
 */
const ROCKETS_SSL_OP_ENABLE_KTLS = UNKNOWN;
/**
 * The last operation has been successful.
 * @var int
 * @cvalue SSL_ERROR_NONE
 */
const ROCKETS_SSL_ERROR_NONE = UNKNOWN;
/**
 * Fatal: the protocol has been violated, or a certificate has been refused.
 * @var int
 * @cvalue SSL_ERROR_SSL
 */
const ROCKETS_SSL_ERROR_SSL = UNKNOWN;
/**
 * Not blocking, or timeout: repeat the call as soon as the descriptor can be read.
 * @var int
 * @cvalue SSL_ERROR_WANT_READ
 */
const ROCKETS_SSL_ERROR_WANT_READ = UNKNOWN;
/**
 * Not blocking, or timeout: repeat the call as soon as the descriptor can be written.
 * @var int
 * @cvalue SSL_ERROR_WANT_WRITE
 */
const ROCKETS_SSL_ERROR_WANT_WRITE = UNKNOWN;
/**
 * Fatal: a system call has failed, see rockets_errno().
 * @var int
 * @cvalue SSL_ERROR_SYSCALL
 */
const ROCKETS_SSL_ERROR_SYSCALL = UNKNOWN;
/**
 * The peer has closed the connection properly.
 * @var int
 * @cvalue SSL_ERROR_ZERO_RETURN
 */
const ROCKETS_SSL_ERROR_ZERO_RETURN = UNKNOWN;
#endif

/** Always returns 1234. Shows that the extension is there. */
function rockets_test(): int {}

/** The error number of the last system call that failed in this thread, for socket_strerror(). */
function rockets_errno(): int {}

/** Creates a socket and returns its descriptor. Programs started by PHP do not inherit it. */
function rockets_socket(int $domain, int $type, int $protocol = 0): int {}

/**
 * Gives a socket its local address.
 *
 * @param string $ip IP address, no host name
 * @param int $port 0 lets the system choose, see rockets_getsockname()
 * @param int $family AF_INET (which is 2) or AF_INET6
 */
function rockets_bind(int $fd, string $ip, int $port, int $family = 2): int {}

/** Prepares a socket to accept connections. A backlog of 0 or less means 128. */
function rockets_listen(int $fd, int $backlog = 128): int {}

/**
 * Waits for a connection and returns its descriptor.
 *
 * @param bool $blocking false for a connection that never blocks, see rockets_set_blocking()
 */
function rockets_accept(int $fd, bool $blocking = true): int {}

/** Connects a socket. The parameters are those of rockets_bind(). */
function rockets_connect(int $fd, string $ip, int $port, int $family = 2): int {}

/**
 * The own address of a socket.
 *
 * @return array{0: string, 1: int}|int IP address and port
 */
function rockets_getsockname(int $fd): array|int {}

/**
 * The address of the peer.
 *
 * @return array{0: string, 1: int}|int IP address and port
 */
function rockets_getpeername(int $fd): array|int {}

/** Closes a descriptor. The system will reuse its number, so no other thread may still use it. */
function rockets_close(int $fd): int {}

/** Ends one or both directions of a connection, $how is 0 (receive), 1 (send) or 2 (both). */
function rockets_shutdown(int $fd, int $how = 2): int {}

/** Switches between waiting (the default) and failing with EAGAIN if there is nothing to do yet. */
function rockets_set_blocking(int $fd, bool $blocking): int {}

/**
 * Sets an option whose value is an int.
 *
 * @param int $value milliseconds for SO_RCVTIMEO and SO_SNDTIMEO, 0 means no limit
 */
function rockets_setsockopt(int $fd, int $level, int $option, int $value): int {}

/** The value of an option, in the unit of rockets_setsockopt(). */
function rockets_getsockopt(int $fd, int $level, int $option): int {}

/**
 * Receives what is there, but not more than $length bytes. Waits if there is nothing.
 *
 * @return string|int an empty string if the peer has closed the connection
 */
function rockets_recv(int $fd, int $length = 128, int $flags = 0): string|int {}

/** Sends data and returns the number of bytes sent, which can be less than there are. */
function rockets_send(int $fd, string $data, int $flags = 0): int {}

/**
 * Sends several strings with one system call and without joining them, for example header and body.
 *
 * @param string[] $parts
 * @return int bytes sent, of all parts together
 */
function rockets_sendv(int $fd, array $parts, int $flags = 0): int {}

/**
 * Sends a file without copying it through PHP.
 *
 * @param int $length 0 means up to the end of the file
 * @return int bytes sent, 0 if $offset is at the end of the file
 */
function rockets_sendfile(int $fd, string $path, int $offset = 0, int $length = 0): int {}

/**
 * Creates a poller, that watches any number of descriptors (epoll or kqueue). It is a descriptor
 * itself: rockets_close() ends it, and several threads can wait for the same one.
 */
function rockets_poll_create(): int {}

/**
 * Watches a descriptor, changes what is watched, or stops it. Closing the descriptor stops it too.
 *
 * @param int $events ROCKETS_POLL_IN, ROCKETS_POLL_OUT, plus ROCKETS_POLL_ONESHOT or
 *                    ROCKETS_POLL_EDGE; 0 stops watching
 */
function rockets_poll_set(int $poll, int $fd, int $events): int {}

/**
 * Waits until something happens.
 *
 * @param int $timeout milliseconds, -1 means no limit
 * @param int $max number of descriptors reported at once
 * @return array<int, int>|int descriptor => ROCKETS_POLL_*, empty after the timeout
 */
function rockets_poll_wait(int $poll, int $timeout = -1, int $max = 256): array|int {}

#ifdef HAVE_ROCKETS_SSL
/**
 * Creates a context: certificate, key and settings for any number of connections, in all threads.
 * It allows TLS 1.2 and 1.3. It cannot be changed any more as soon as a connection uses it.
 */
function rockets_SSL_CTX_new(): int {}

/** Ends a context. Connections that use it can go on. */
function rockets_SSL_CTX_free(int $ctx): int {}

/**
 * Switches options on, ROCKETS_SSL_OP_* or any SSL_OP_* of OpenSSL.
 *
 * @return int all options that are on now
 */
function rockets_SSL_CTX_set_options(int $ctx, int $options): int {}

/** The lowest version allowed, ROCKETS_TLS1_2 or ROCKETS_TLS1_3. */
function rockets_SSL_CTX_set_min_proto_version(int $ctx, int $version): int {}

/**
 * The groups allowed for the key exchange, the preferred one first. -1 if OpenSSL does not know one of them.
 *
 * @param string $groups names separated by colons, for example 'X25519MLKEM768:X25519'
 */
function rockets_SSL_CTX_set_groups(int $ctx, string $groups): int {}

/** Loads a certificate (PEM), followed by those of the intermediate authorities, if there are any. */
function rockets_SSL_CTX_use_certificate_file(int $ctx, string $path): int {}

/** Loads the private key (PEM). Fails if it does not belong to the certificate, that has to be loaded before. */
function rockets_SSL_CTX_use_PrivateKey_file(int $ctx, string $path): int {}

/**
 * The protocols a server supports or a client offers (ALPN), the preferred one first.
 * A server refuses clients that offer none of them.
 *
 * @param string[] $protocols for example ['h2', 'http/1.1']
 */
function rockets_SSL_CTX_set_alpn_protos(int $ctx, array $protocols): int {}

/**
 * Uses the certificate of another context for a host name (SNI). Everything else is taken from $ctx.
 *
 * @param string $name for example 'example.com' or '*.example.com', which stands for one label
 */
function rockets_SSL_CTX_add_host(int $ctx, string $name, int $host_ctx): int {}

/** The authorities whose certificates are accepted (PEM), or those of the system without $path. */
function rockets_SSL_CTX_load_verify_locations(int $ctx, ?string $path = null): int {}

/** What to check, ROCKETS_SSL_VERIFY_*. Clients check the server unless told otherwise. */
function rockets_SSL_CTX_set_verify(int $ctx, int $mode): int {}

/** Creates a TLS connection. Only one thread can use it at a time, any other gets an Error. */
function rockets_SSL_new(int $ctx): int {}

/** Ends a TLS connection. Does not close the descriptor. */
function rockets_SSL_free(int $ssl): int {}

/** Connects a TLS connection with a socket. */
function rockets_SSL_set_fd(int $ssl, int $fd): int {}

/** Handshake of the server. Returns 0 when it is complete. */
function rockets_SSL_accept(int $ssl): int {}

/**
 * Handshake of the client. Returns 0 when it is complete.
 *
 * @param string $host name (or IP address) of the server, its certificate has to be valid for it
 */
function rockets_SSL_connect(int $ssl, string $host): int {}

/**
 * Receives up to $length bytes. There are never more than 16384 at once.
 *
 * @return string|int an empty string if the peer has closed the connection properly
 */
function rockets_SSL_read(int $ssl, int $length = 16384): string|int {}

/** Sends data. Returns less than its length only if the descriptor does not block or has a timeout. */
function rockets_SSL_write(int $ssl, string $data): int {}

/** Sends a file, with the parameters of rockets_sendfile(). */
function rockets_SSL_sendfile(int $ssl, string $path, int $offset = 0, int $length = 0): int {}

/**
 * Whether data has already been read from the socket. Ask before waiting with rockets_poll_wait(),
 * the poller does not know about it.
 */
function rockets_SSL_has_pending(int $ssl): bool {}

/** Tells the peer that nothing will follow. Call it before rockets_close(). */
function rockets_SSL_shutdown(int $ssl): int {}

/** Result of the last operation of this connection, ROCKETS_SSL_ERROR_*. */
function rockets_SSL_get_error(int $ssl): int {}

/** Why the last function rockets_SSL_* that failed in this thread did so. */
function rockets_SSL_error(): string {}

/**
 * What has been negotiated.
 *
 * @return array{version: string, cipher: string, group: string, alpn: string, host: string, resumed: bool}
 */
function rockets_SSL_get_info(int $ssl): array {}
#endif
