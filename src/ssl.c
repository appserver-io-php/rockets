/**
 * ssl.c
 *
 * NOTICE OF LICENSE
 *
 * This source file is subject to version 3.01 of the PHP license,
 * that is bundled with this package in the file LICENSE, and is
 * available through the world-wide-web at the following url:
 * http://www.php.net/license/3_01.txt
 *
 * If you did not receive a copy of the PHP license and are unable to
 * obtain it through the world-wide-web, please send a note to
 * license@php.net so we can mail you a copy immediately.
 */

/**
 * A PHP extension to get real system socket functionality in php userland.
 *
 * @copyright  	Copyright (c) 2014 <info@techdivision.com> - TechDivision GmbH
 * @license    	http://www.php.net/license/3_01.txt
 *              PHP License (PHP 3_01)
 * @author      Johann Zelger <jz@appserver.io>
 */

/*
 * TLS with OpenSSL 3 or later.
 *
 * PHP sees contexts (certificate, key, settings) and connections as integers, like descriptors. So
 * any thread can use them. But behind them is memory, and OpenSSL does not check anything: a
 * connection used by two threads at once, or after its end, would corrupt the process. Therefore
 * the integers are handles into a table, not pointers:
 *
 *   handle = generation << 32 | index
 *
 * The generation of an entry changes when it is freed, so an old handle never finds the next user
 * of the entry. The state of an entry is one atomic word, there is no lock on the way to a
 * connection:
 *
 *   state = generation << 32 | kind << 30 | users
 *
 * A connection has one user or none, a second one gets an Error. It cannot wait, because the first
 * one may be waiting for the network. A context may have any number of users as long as they only
 * create connections. Who changes or frees it has to be alone.
 *
 * Handshakes read the settings of their context long after rockets_SSL_new(). So a context cannot
 * be changed any more as soon as something refers to it, see "frozen".
 *
 * Between OpenSSL and the socket there is a BIO of our own. That of OpenSSL needs a system call for
 * every message of a handshake, and cannot cope with sockets that accept half a record. See "input
 * and output".
 *
 * Nothing that can leave the function without returning (memory limit!) may happen between
 * rockets_enter() and rockets_leave(), or the entry would stay in use forever.
 */

#include "php_rockets.h"
#include "ext/standard/file.h"
#include "main/fopen_wrappers.h"

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#if SIZEOF_ZEND_LONG < 8
# error "TLS needs a 64-bit platform, use --disable-rockets-ssl"
#endif

#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
# define MSG_NOSIGNAL 0 /* PHP ignores SIGPIPE anyway */
#endif

/* The largest record of TLS. */
#define ROCKETS_RECORD 16384
/* How much is encrypted before it is sent: four records with everything that TLS adds to them. */
#define ROCKETS_BATCH      (4 * ROCKETS_RECORD)
#define ROCKETS_RECORD_MAX (ROCKETS_RECORD + 256)
#define ROCKETS_OUT_SIZE   (4 * ROCKETS_RECORD_MAX)

/* Whether data is collected too, or only the messages of a handshake. It is a question of what is
 * more expensive, a system call or a copy. Sending through the loopback interface, collecting saves
 * a third of the CPU time on macOS, but costs 5 % more on Linux. */
#ifdef __linux__
# define ROCKETS_COLLECT_DATA false
#else
# define ROCKETS_COLLECT_DATA true
#endif

/* {{{ types */
typedef struct _rockets_host {
	struct _rockets_host *next;
	SSL_CTX *ssl_ctx;
	char name[];
} rockets_host;

/* Belongs to an SSL_CTX and lives as long as that, which may be longer than its handle. */
typedef struct {
	SSL_CTX *ssl_ctx;
	unsigned char *alpn;       /* list in the format of the protocol, or NULL */
	unsigned int alpn_len;
	rockets_host *hosts;
	int verify;                /* ROCKETS_SSL_VERIFY_*, -1 if PHP has not decided */
	atomic_bool frozen;        /* a connection or another context refers to it */
} rockets_ctx;

/* Why something failed. */
typedef struct {
	unsigned long code;        /* of the error queue of OpenSSL */
	long verify;               /* X509_V_ERR_*, or X509_V_OK */
	int sys;                   /* errno */
} rockets_reason;

typedef struct {
	SSL *ssl;
	rockets_ctx *ctx;          /* where it comes from; a host name can change the SSL_CTX of ssl */
	int fd;
	bool eof;                  /* the peer has closed the socket */
	bool collect;              /* do not send every record at once */
	char *out;                 /* ROCKETS_OUT_SIZE bytes for records that wait to be sent, or NULL */
	size_t out_len, out_sent;
	size_t out_data;           /* bytes of PHP in them */
	size_t taken;              /* bytes that PHP will pass again, although they are in "out" */
	int error;                 /* SSL_ERROR_* of the last operation */
	bool broken;               /* OpenSSL forbids any operation after a fatal error */
	rockets_reason reason;
} rockets_ssl;
/* }}} */

static int rockets_ctx_index = -1;                /* of our data in an SSL_CTX */
static BIO_METHOD *rockets_bio;
static _Thread_local rockets_reason rockets_last; /* for rockets_SSL_error() */

/* {{{ table of handles */
enum { ROCKETS_FREE, ROCKETS_CTX, ROCKETS_SSL };

#define ROCKETS_ENTRY_USERS    UINT64_C(0x3fffffff)
#define ROCKETS_ENTRY_ALONE    ROCKETS_ENTRY_USERS   /* value of users for exclusive use */
#define ROCKETS_ENTRY_KIND(k)  ((uint64_t) (k) << 30)
#define ROCKETS_ENTRY_ID(s)    ((s) & ~ROCKETS_ENTRY_USERS)

typedef struct {
	_Atomic uint64_t state;
	union {
		void *data;
		uint32_t next_free;    /* index + 1 */
	};
} rockets_entry;

/* The table grows by blocks that never move, so entries can be read without the lock. */
#define ROCKETS_BLOCK_SIZE 1024
#define ROCKETS_BLOCKS     4096
static _Atomic(rockets_entry *) rockets_blocks[ROCKETS_BLOCKS];
static pthread_mutex_t rockets_table_lock = PTHREAD_MUTEX_INITIALIZER; /* for the next two */
static uint32_t rockets_table_size, rockets_first_free;

static zend_always_inline rockets_entry *rockets_entry_at(uint32_t index)
{
	if (UNEXPECTED(index / ROCKETS_BLOCK_SIZE >= ROCKETS_BLOCKS)) {
		return NULL;
	}
	rockets_entry *block = atomic_load_explicit(&rockets_blocks[index / ROCKETS_BLOCK_SIZE], memory_order_acquire);
	return EXPECTED(block) ? &block[index % ROCKETS_BLOCK_SIZE] : NULL;
}

/* Returns the handle, or 0 if the table is full. */
static zend_long rockets_register(void *data, int kind)
{
	uint32_t index;

	pthread_mutex_lock(&rockets_table_lock);
	if (rockets_first_free) {
		index = rockets_first_free - 1;
		rockets_first_free = rockets_entry_at(index)->next_free;
	} else {
		index = rockets_table_size;
		if (index == ROCKETS_BLOCKS * ROCKETS_BLOCK_SIZE) {
			pthread_mutex_unlock(&rockets_table_lock);
			return 0;
		}
		if (index % ROCKETS_BLOCK_SIZE == 0) {
			rockets_entry *block = pecalloc(ROCKETS_BLOCK_SIZE, sizeof(*block), 1);
			for (int i = 0; i < ROCKETS_BLOCK_SIZE; i++) {
				atomic_init(&block[i].state, UINT64_C(1) << 32);
			}
			atomic_store_explicit(&rockets_blocks[index / ROCKETS_BLOCK_SIZE], block, memory_order_release);
		}
		rockets_table_size++;
	}
	pthread_mutex_unlock(&rockets_table_lock);

	rockets_entry *entry = rockets_entry_at(index);
	uint64_t generation = atomic_load_explicit(&entry->state, memory_order_relaxed) >> 32;
	entry->data = data;
	atomic_store_explicit(&entry->state, generation << 32 | ROCKETS_ENTRY_KIND(kind), memory_order_release);
	return (zend_long) (generation << 32 | index);
}

/* Starts to use what a handle (the first argument if nothing else is said) stands for. Throws and
 * returns NULL if there is nothing, or if it is in use. */
static rockets_entry *rockets_enter(zend_long handle, uint32_t arg, int kind, bool alone)
{
	rockets_entry *entry = handle > 0 ? rockets_entry_at((uint32_t) handle) : NULL;
	uint64_t id = ((uint64_t) handle >> 32) << 32 | ROCKETS_ENTRY_KIND(kind);

	if (EXPECTED(entry)) {
		uint64_t state = atomic_load_explicit(&entry->state, memory_order_relaxed);
		while (ROCKETS_ENTRY_ID(state) == id) {
			uint64_t users = state & ROCKETS_ENTRY_USERS;
			if (UNEXPECTED(alone ? users != 0 : users >= ROCKETS_ENTRY_ALONE - 1)) {
				zend_throw_error(NULL, "The %s is in use by another thread", kind == ROCKETS_CTX ? "TLS context" : "TLS connection");
				return NULL;
			}
			/* acquire: see everything that the previous user has done */
			if (atomic_compare_exchange_weak_explicit(&entry->state, &state, alone ? id | ROCKETS_ENTRY_ALONE : state + 1,
					memory_order_acquire, memory_order_relaxed)) {
				return entry;
			}
		}
	}
	zend_argument_value_error(arg, "must be a valid TLS %s", kind == ROCKETS_CTX ? "context" : "connection");
	return NULL;
}

static zend_always_inline void rockets_leave(rockets_entry *entry, bool alone)
{
	atomic_fetch_sub_explicit(&entry->state, alone ? ROCKETS_ENTRY_ALONE : 1, memory_order_release);
}

/* Instead of rockets_leave(), by a user who is alone. Makes all handles of the entry invalid. */
static void rockets_unregister(rockets_entry *entry, zend_long handle)
{
	uint64_t generation = ((uint64_t) handle >> 32) + 1;

	if (generation > INT32_MAX) {
		generation = 1;        /* handles are positive */
	}
	atomic_store_explicit(&entry->state, generation << 32 | ROCKETS_ENTRY_KIND(ROCKETS_FREE), memory_order_release);
	pthread_mutex_lock(&rockets_table_lock);
	entry->next_free = rockets_first_free;
	rockets_first_free = (uint32_t) handle + 1;
	pthread_mutex_unlock(&rockets_table_lock);
}
/* }}} */

/* {{{ reasons of failures */

/* Remembers the first error in the queue, it is the most specific one, and returns -1. */
static int rockets_failed(void)
{
	rockets_last = (rockets_reason) {.code = ERR_peek_error(), .verify = X509_V_OK};
	ERR_clear_error();
	return -1;
}

static int rockets_failed_sys(int error)
{
	rockets_last = (rockets_reason) {.verify = X509_V_OK, .sys = error};
	rockets_error = error;
	return -1;
}

/* After an operation of a connection that did not succeed. */
static int rockets_ssl_failed(rockets_ssl *conn, int result)
{
	int error = errno;

	conn->error = SSL_get_error(conn->ssl, result);
	conn->broken = conn->error == SSL_ERROR_SSL || conn->error == SSL_ERROR_SYSCALL;
	conn->reason = (rockets_reason) {.code = ERR_peek_error(), .verify = SSL_get_verify_result(conn->ssl)};
	if (conn->error != SSL_ERROR_SSL && conn->error != SSL_ERROR_ZERO_RETURN) {
		conn->reason.sys = rockets_error = error;
	}
	ERR_clear_error();
	rockets_last = conn->reason;
	return -1;
}

PHP_FUNCTION(rockets_SSL_error)
{
	const rockets_reason *r = &rockets_last;
	const char *text = NULL;

	ZEND_PARSE_PARAMETERS_NONE();

	if (r->code && ERR_SYSTEM_ERROR(r->code)) {
		RETURN_STRING(strerror(ERR_GET_REASON(r->code)));
	}
	if (r->code) {
		text = ERR_reason_error_string(r->code);
		if (text == NULL) {
			RETURN_STR(zend_strpprintf(0, "OpenSSL error %lx", r->code));
		}
		if (r->verify != X509_V_OK && ERR_GET_REASON(r->code) == SSL_R_CERTIFICATE_VERIFY_FAILED) {
			RETURN_STR(zend_strpprintf(0, "%s: %s", text, X509_verify_cert_error_string(r->verify)));
		}
		RETURN_STRING(text);
	}
	if (r->sys) {
		RETURN_STRING(strerror(r->sys));
	}
	RETURN_EMPTY_STRING();
}
/* }}} */

/* {{{ input and output
 *
 * While "collect" is set, records are not sent but appended to "out". They leave
 *   - when "out" is full,
 *   - before a handshake waits for an answer,
 *   - at the end of the operation, see rockets_ssl_flush().
 * The buffer only exists as long as there is something in it, an idle connection does not need it.
 *
 * "out" also takes what a socket that does not block refuses. So OpenSSL never has to keep half a
 * record. It would insist on getting the same data again, and end the connection if it is shorter. */

/* Whether it makes sense to try again later. */
static zend_always_inline bool rockets_temporary(int error)
{
	return error == EAGAIN || error == EWOULDBLOCK || error == EINTR;
}

/* Returns false, and the reason in errno, if something is left. */
static bool rockets_out_send(rockets_ssl *conn)
{
	while (conn->out_sent < conn->out_len) {
		ssize_t n = send(conn->fd, conn->out + conn->out_sent, conn->out_len - conn->out_sent, MSG_NOSIGNAL);
		if (n < 0) {
			return false;
		}
		conn->out_sent += (size_t) n;
	}
	conn->out_len = conn->out_sent = conn->out_data = 0;
	return true;
}

static int rockets_bio_write(BIO *bio, const char *data, size_t len, size_t *written)
{
	rockets_ssl *conn = BIO_get_data(bio);
	size_t sent = 0;

	BIO_clear_retry_flags(bio);
	if (!conn->collect || len > ROCKETS_OUT_SIZE - conn->out_len) {
		/* The order has to be kept, so what is waiting goes first. */
		if (conn->out_len && !rockets_out_send(conn) && !rockets_temporary(errno)) {
			return 0;
		}
		if (conn->out_len == 0 && !(conn->collect && len <= ROCKETS_OUT_SIZE)) {
			ssize_t n = send(conn->fd, data, len, MSG_NOSIGNAL);
			if (n < 0 && !rockets_temporary(errno)) {
				return 0;
			}
			sent = n > 0 ? (size_t) n : 0;
		}
	}

	size_t rest = len - sent;
	if (rest > ROCKETS_OUT_SIZE - conn->out_len) {
		*written = sent;
		if (sent == 0) {
			BIO_set_retry_write(bio);
		}
		return sent > 0;
	}
	if (rest) {
		if (conn->out == NULL) {
			conn->out = pemalloc(ROCKETS_OUT_SIZE, 1);
		}
		memcpy(conn->out + conn->out_len, data + sent, rest);
		conn->out_len += rest;
	}
	*written = len;
	return 1;
}

static int rockets_bio_read(BIO *bio, char *data, size_t len, size_t *received)
{
	rockets_ssl *conn = BIO_get_data(bio);

	BIO_clear_retry_flags(bio);
	if (conn->collect && conn->out_len && !rockets_out_send(conn)) {
		if (rockets_temporary(errno)) {
			BIO_set_retry_write(bio); /* OpenSSL reports WANT_WRITE then, although it wants to read */
		}
		return 0;
	}
	ssize_t n = recv(conn->fd, data, len, 0);
	if (n <= 0) {
		conn->eof = n == 0;
		if (n < 0 && rockets_temporary(errno)) {
			BIO_set_retry_read(bio);
		}
		return 0;
	}
	*received = (size_t) n;
	return 1;
}

static long rockets_bio_ctrl(BIO *bio, int cmd, long larg, void *parg)
{
	switch (cmd) {
		case BIO_CTRL_FLUSH:
			return 1;          /* it is us who decide when to send */
		case BIO_CTRL_EOF:
			return ((rockets_ssl *) BIO_get_data(bio))->eof;
		default:
			return 0;
	}
}

static int rockets_bio_create(BIO *bio)
{
	BIO_set_init(bio, 1);
	return 1;
}

/* Ends an operation that has collected something. Returns false if not everything could be sent. */
static bool rockets_ssl_flush(rockets_ssl *conn)
{
	conn->collect = false;
	if (conn->out == NULL) {
		return true;
	}
	if (rockets_out_send(conn)) {
		free(conn->out);
		conn->out = NULL;
		return true;
	}
	return false;
}

/* The same as rockets_ssl_failed(), if it was rockets_ssl_flush() that has failed. */
static int rockets_flush_failed(rockets_ssl *conn)
{
	int error = errno;

	conn->broken = !rockets_temporary(error);
	conn->error = conn->broken ? SSL_ERROR_SYSCALL : SSL_ERROR_WANT_WRITE;
	rockets_failed_sys(error);
	conn->reason = rockets_last;
	return -1;
}
/* }}} */

/* {{{ callbacks */

/* Without it OpenSSL would ask for the password of an encrypted key on the terminal, and wait. */
static int rockets_on_password(char *buffer, int size, int writing, void *arg)
{
	return -1;
}

/* The last reference to an SSL_CTX is gone. */
static void rockets_ctx_dtor(void *parent, void *data, CRYPTO_EX_DATA *ad, int index, long argl, void *argp)
{
	rockets_ctx *ctx = data;

	if (ctx) {
		for (rockets_host *host = ctx->hosts, *next; host; host = next) {
			next = host->next;
			SSL_CTX_free(host->ssl_ctx);
			free(host);
		}
		free(ctx->alpn);
		free(ctx);
	}
}

/* Case does not matter, "*" at the beginning stands for exactly one label. */
static bool rockets_host_matches(const char *pattern, const char *name)
{
	if (pattern[0] == '*' && pattern[1] == '.') {
		const char *dot = strchr(name, '.');
		return dot && dot != name && strcasecmp(pattern + 1, dot) == 0;
	}
	return strcasecmp(pattern, name) == 0;
}

/* The client has sent a host name: take the certificate of that host. */
static int rockets_on_host(SSL *ssl, int *alert, void *arg)
{
	const rockets_ssl *conn = SSL_get_app_data(ssl);
	const char *name = SSL_get_servername(ssl, TLSEXT_NAMETYPE_host_name);
	const rockets_host *best = NULL;

	if (conn == NULL || name == NULL) {
		return SSL_TLSEXT_ERR_NOACK;
	}
	for (const rockets_host *host = conn->ctx->hosts; host; host = host->next) {
		if (rockets_host_matches(host->name, name)) {
			best = host;
			if (host->name[0] != '*') {
				break;         /* the exact name wins */
			}
		}
	}
	if (best) {
		if (SSL_set_SSL_CTX(ssl, best->ssl_ctx) == NULL
		 /* Certificates of clients are still checked against the authorities of the original context. */
		 || !SSL_set1_verify_cert_store(ssl, SSL_CTX_get_cert_store(conn->ctx->ssl_ctx))) {
			*alert = SSL_AD_INTERNAL_ERROR;
			return SSL_TLSEXT_ERR_ALERT_FATAL;
		}
		SSL_set_client_CA_list(ssl, SSL_dup_CA_list(SSL_CTX_get_client_CA_list(conn->ctx->ssl_ctx)));
	}
	return SSL_TLSEXT_ERR_OK;
}

/* The client has sent a list of protocols: take the first of ours that is in it. */
static int rockets_on_alpn(SSL *ssl, const unsigned char **out, unsigned char *out_len,
	const unsigned char *in, unsigned int in_len, void *arg)
{
	/* Not from arg: the host name may have changed the SSL_CTX before. */
	const rockets_ssl *conn = SSL_get_app_data(ssl);

	if (conn == NULL || conn->ctx->alpn == NULL) {
		return SSL_TLSEXT_ERR_NOACK;
	}
	if (SSL_select_next_proto((unsigned char **) out, out_len, conn->ctx->alpn, conn->ctx->alpn_len, in, in_len)
			!= OPENSSL_NPN_NEGOTIATED) {
		return SSL_TLSEXT_ERR_ALERT_FATAL; /* RFC 7301: no_application_protocol */
	}
	return SSL_TLSEXT_ERR_OK;
}
/* }}} */

/* {{{ contexts */
PHP_FUNCTION(rockets_SSL_CTX_new)
{
	ZEND_PARSE_PARAMETERS_NONE();

	ERR_clear_error();
	SSL_CTX *ssl_ctx = SSL_CTX_new(TLS_method());
	if (ssl_ctx == NULL) {
		RETURN_LONG(rockets_failed());
	}
	rockets_ctx *ctx = pecalloc(1, sizeof(*ctx), 1);
	ctx->ssl_ctx = ssl_ctx;
	ctx->verify = -1;
	if (!SSL_CTX_set_ex_data(ssl_ctx, rockets_ctx_index, ctx)) {
		free(ctx);
		SSL_CTX_free(ssl_ctx);
		RETURN_LONG(rockets_failed());
	}

	SSL_CTX_set_min_proto_version(ssl_ctx, TLS1_2_VERSION);
	SSL_CTX_set_options(ssl_ctx, SSL_OP_NO_RENEGOTIATION | SSL_OP_CIPHER_SERVER_PREFERENCE | SSL_OP_PRIORITIZE_CHACHA);
	/* PARTIAL and MOVING: rockets_SSL_write() can be continued with the rest of the data.
	 * RELEASE_BUFFERS: an idle connection does not keep its buffers. */
	SSL_CTX_set_mode(ssl_ctx, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER
		| SSL_MODE_AUTO_RETRY | SSL_MODE_RELEASE_BUFFERS);
	/* Read as much as the socket has. Otherwise every record needs two system calls, one for its header. */
	SSL_CTX_set_read_ahead(ssl_ctx, 1);
	/* Sessions are resumed with tickets, that the client keeps. The cache of the server is not needed for
	 * that, all threads would wait for its lock. */
	SSL_CTX_set_session_cache_mode(ssl_ctx, SSL_SESS_CACHE_OFF);
	SSL_CTX_set_session_id_context(ssl_ctx, (const unsigned char *) "rockets", sizeof("rockets") - 1);
	SSL_CTX_set_default_passwd_cb(ssl_ctx, rockets_on_password);
	SSL_CTX_set_tlsext_servername_callback(ssl_ctx, rockets_on_host);
	SSL_CTX_set_alpn_select_cb(ssl_ctx, rockets_on_alpn, NULL);

	zend_long handle = rockets_register(ctx, ROCKETS_CTX);
	if (handle == 0) {
		SSL_CTX_free(ssl_ctx);
		RETURN_LONG(rockets_failed_sys(EMFILE));
	}
	RETURN_LONG(handle);
}

/* The context of the first argument, to change it. */
static zend_always_inline rockets_entry *rockets_enter_ctx(zend_long handle, rockets_ctx **ctx)
{
	rockets_entry *entry = rockets_enter(handle, 1, ROCKETS_CTX, true);
	if (EXPECTED(entry)) {
		*ctx = entry->data;
		if (UNEXPECTED(atomic_load_explicit(&(*ctx)->frozen, memory_order_relaxed))) {
			rockets_leave(entry, true);
			zend_throw_error(NULL, "The TLS context has been used and cannot be changed any more");
			return NULL;
		}
		ERR_clear_error();
	}
	return entry;
}

PHP_FUNCTION(rockets_SSL_CTX_free)
{
	zend_long handle;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter(handle, 1, ROCKETS_CTX, true);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	rockets_ctx *ctx = entry->data;
	rockets_unregister(entry, handle);
	SSL_CTX_free(ctx->ssl_ctx);
	RETURN_LONG(0);
}

PHP_FUNCTION(rockets_SSL_CTX_set_options)
{
	zend_long handle, options;
	rockets_ctx *ctx;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_LONG(options)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	options = (zend_long) SSL_CTX_set_options(ctx->ssl_ctx, (uint64_t) options);
	rockets_leave(entry, true);
	RETURN_LONG(options);
}

PHP_FUNCTION(rockets_SSL_CTX_set_min_proto_version)
{
	zend_long handle, version;
	rockets_ctx *ctx;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_LONG(version)
	ZEND_PARSE_PARAMETERS_END();

	if (version != TLS1_2_VERSION && version != TLS1_3_VERSION) {
		zend_argument_value_error(2, "must be either ROCKETS_TLS1_2 or ROCKETS_TLS1_3");
		RETURN_THROWS();
	}
	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	int result = SSL_CTX_set_min_proto_version(ctx->ssl_ctx, (int) version) ? 0 : rockets_failed();
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

PHP_FUNCTION(rockets_SSL_CTX_set_groups)
{
	zend_long handle;
	char *groups;
	size_t groups_len;
	rockets_ctx *ctx;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_PATH(groups, groups_len) /* no path, but no null bytes either */
	ZEND_PARSE_PARAMETERS_END();

	if (groups_len == 0) {
		zend_argument_value_error(2, "must not be empty");
		RETURN_THROWS();
	}
	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	int result = 0;
	if (SSL_CTX_set1_groups_list(ctx->ssl_ctx, groups) != 1) {
		/* OpenSSL does not say anything about names that it does not know. */
		result = ERR_peek_error() ? rockets_failed() : rockets_failed_sys(EINVAL);
	}
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

/* Checks a path and makes it absolute, because every thread of PHP has a working directory of its own. */
static bool rockets_full_path(const char *path, char *full)
{
	if (php_check_open_basedir(path)) {
		rockets_failed_sys(EPERM);
		return false;
	}
	if (expand_filepath(path, full) == NULL) {
		rockets_failed_sys(ENAMETOOLONG);
		return false;
	}
	return true;
}

PHP_FUNCTION(rockets_SSL_CTX_use_certificate_file)
{
	char *path, full[MAXPATHLEN];
	size_t path_len;
	zend_long handle;
	rockets_ctx *ctx;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_PATH(path, path_len)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_full_path(path, full)) {
		RETURN_LONG(-1);
	}
	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	int result = SSL_CTX_use_certificate_chain_file(ctx->ssl_ctx, full) == 1 ? 0 : rockets_failed();
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

PHP_FUNCTION(rockets_SSL_CTX_use_PrivateKey_file)
{
	char *path, full[MAXPATHLEN];
	size_t path_len;
	zend_long handle;
	rockets_ctx *ctx;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_PATH(path, path_len)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_full_path(path, full)) {
		RETURN_LONG(-1);
	}
	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	int result = SSL_CTX_use_PrivateKey_file(ctx->ssl_ctx, full, SSL_FILETYPE_PEM) == 1
		&& SSL_CTX_check_private_key(ctx->ssl_ctx) == 1 ? 0 : rockets_failed();
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

PHP_FUNCTION(rockets_SSL_CTX_load_verify_locations)
{
	char *path = NULL, full[MAXPATHLEN];
	size_t path_len;
	zend_long handle;
	rockets_ctx *ctx;
	int result;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_OPTIONAL
		Z_PARAM_PATH_OR_NULL(path, path_len)
	ZEND_PARSE_PARAMETERS_END();

	if (path && !rockets_full_path(path, full)) {
		RETURN_LONG(-1);
	}
	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	if (path) {
		result = SSL_CTX_load_verify_file(ctx->ssl_ctx, full) == 1 ? 0 : rockets_failed();
		if (result == 0) {
			/* A server tells its clients which authorities it accepts. */
			STACK_OF(X509_NAME) *names = SSL_load_client_CA_file(full);
			if (names) {
				SSL_CTX_set_client_CA_list(ctx->ssl_ctx, names);
			}
			ERR_clear_error();
		}
	} else {
		result = SSL_CTX_set_default_verify_paths(ctx->ssl_ctx) == 1 ? 0 : rockets_failed();
	}
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

PHP_FUNCTION(rockets_SSL_CTX_set_verify)
{
	zend_long handle, mode;
	rockets_ctx *ctx;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_LONG(mode)
	ZEND_PARSE_PARAMETERS_END();

	if (mode != SSL_VERIFY_NONE && mode != SSL_VERIFY_PEER && mode != (SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT)) {
		zend_argument_value_error(2, "must be ROCKETS_SSL_VERIFY_NONE, or ROCKETS_SSL_VERIFY_PEER "
			"optionally with ROCKETS_SSL_VERIFY_FAIL_IF_NO_PEER_CERT");
		RETURN_THROWS();
	}
	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	ctx->verify = (int) mode;
	rockets_leave(entry, true);
	RETURN_LONG(0);
}

PHP_FUNCTION(rockets_SSL_CTX_set_alpn_protos)
{
	zend_long handle;
	HashTable *list;
	rockets_ctx *ctx;
	zval *item;
	size_t len = 0;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_ARRAY_HT(list)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_strings_only(list, 2)) {
		RETURN_THROWS();
	}
	ZEND_HASH_FOREACH_VAL(list, item) {
		ZVAL_DEREF(item);
		if (Z_STRLEN_P(item) == 0 || Z_STRLEN_P(item) > 255) {
			zend_argument_value_error(2, "must contain only names of 1 to 255 bytes");
			RETURN_THROWS();
		}
		len += Z_STRLEN_P(item) + 1;
	} ZEND_HASH_FOREACH_END();
	if (len == 0 || len > 65535) {
		zend_argument_value_error(2, len ? "is too long" : "must not be empty");
		RETURN_THROWS();
	}

	/* Every name follows its length. */
	unsigned char *alpn = pemalloc(len, 1), *p = alpn;
	ZEND_HASH_FOREACH_VAL(list, item) {
		ZVAL_DEREF(item);
		*p++ = (unsigned char) Z_STRLEN_P(item);
		memcpy(p, Z_STRVAL_P(item), Z_STRLEN_P(item));
		p += Z_STRLEN_P(item);
	} ZEND_HASH_FOREACH_END();

	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		free(alpn);
		RETURN_THROWS();
	}
	int result = 0;
	if (SSL_CTX_set_alpn_protos(ctx->ssl_ctx, alpn, (unsigned int) len) != 0) { /* 0 is success here */
		free(alpn);
		result = rockets_failed();
	} else {
		free(ctx->alpn);
		ctx->alpn = alpn;
		ctx->alpn_len = (unsigned int) len;
	}
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

PHP_FUNCTION(rockets_SSL_CTX_add_host)
{
	zend_long handle, host_handle;
	char *name;
	size_t name_len;
	rockets_ctx *ctx;

	ZEND_PARSE_PARAMETERS_START(3, 3)
		Z_PARAM_LONG(handle)
		Z_PARAM_PATH(name, name_len)
		Z_PARAM_LONG(host_handle)
	ZEND_PARSE_PARAMETERS_END();

	if (name_len == 0) {
		zend_argument_value_error(2, "must not be empty");
		RETURN_THROWS();
	}
	if (host_handle == handle) {
		zend_argument_value_error(3, "must be another context");
		RETURN_THROWS();
	}
	rockets_entry *entry = rockets_enter_ctx(handle, &ctx);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	rockets_entry *host_entry = rockets_enter(host_handle, 3, ROCKETS_CTX, false);
	if (host_entry == NULL) {
		rockets_leave(entry, true);
		RETURN_THROWS();
	}
	rockets_ctx *host_ctx = host_entry->data;
	bool nested = host_ctx->hosts != NULL;
	if (!nested) {
		rockets_host *host = pemalloc(sizeof(*host) + name_len + 1, 1);
		memcpy(host->name, name, name_len + 1);
		SSL_CTX_up_ref(host_ctx->ssl_ctx);
		host->ssl_ctx = host_ctx->ssl_ctx;
		host->next = ctx->hosts;
		ctx->hosts = host;
		atomic_store_explicit(&host_ctx->frozen, true, memory_order_relaxed);
	}
	rockets_leave(host_entry, false);
	rockets_leave(entry, true);
	if (nested) {
		/* Contexts that refer to each other would never be freed. */
		zend_argument_value_error(3, "must not have hosts itself");
		RETURN_THROWS();
	}
	RETURN_LONG(0);
}
/* }}} */

/* {{{ connections */
static void rockets_ssl_destroy(rockets_ssl *conn)
{
	SSL_CTX *ssl_ctx = conn->ctx->ssl_ctx;

	SSL_free(conn->ssl);
	SSL_CTX_free(ssl_ctx);
	free(conn->out);
	free(conn);
}

PHP_FUNCTION(rockets_SSL_new)
{
	zend_long handle;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter(handle, 1, ROCKETS_CTX, false);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	rockets_ctx *ctx = entry->data;
	atomic_store_explicit(&ctx->frozen, true, memory_order_relaxed);
	ERR_clear_error();
	SSL *ssl = SSL_new(ctx->ssl_ctx);
	if (ssl) {
		SSL_CTX_up_ref(ctx->ssl_ctx); /* keeps ctx, even if a host name changes that of ssl */
	}
	rockets_leave(entry, false);
	if (ssl == NULL) {
		RETURN_LONG(rockets_failed());
	}

	rockets_ssl *conn = pecalloc(1, sizeof(*conn), 1);
	conn->ssl = ssl;
	conn->ctx = ctx;
	conn->fd = -1;
	SSL_set_app_data(ssl, conn);

	handle = rockets_register(conn, ROCKETS_SSL);
	if (handle == 0) {
		rockets_ssl_destroy(conn);
		RETURN_LONG(rockets_failed_sys(EMFILE));
	}
	RETURN_LONG(handle);
}

/* The connection of the first argument. */
static zend_always_inline rockets_entry *rockets_enter_ssl(zend_long handle, rockets_ssl **conn)
{
	rockets_entry *entry = rockets_enter(handle, 1, ROCKETS_SSL, true);
	if (EXPECTED(entry)) {
		*conn = entry->data;
	}
	return entry;
}

/* Before every operation. Returns false if there must not be any. */
static zend_always_inline bool rockets_ssl_ready(rockets_ssl *conn)
{
	if (UNEXPECTED(conn->broken)) {
		rockets_last = conn->reason;
		return false;
	}
	/* SSL_get_error() looks at the queue, that may contain errors of others. */
	ERR_clear_error();
	errno = 0;
	conn->error = SSL_ERROR_NONE;
	return true;
}

PHP_FUNCTION(rockets_SSL_free)
{
	zend_long handle;
	rockets_ssl *conn;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	rockets_unregister(entry, handle);
	rockets_ssl_destroy(conn);
	RETURN_LONG(0);
}

PHP_FUNCTION(rockets_SSL_set_fd)
{
	zend_long handle, arg_fd;
	rockets_ssl *conn;
	int fd;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_LONG(arg_fd)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 2, &fd)) {
		RETURN_THROWS();
	}
	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	int result = 0;
	ERR_clear_error();
	if (SSL_get_options(conn->ssl) & SSL_OP_ENABLE_KTLS) {
		/* Only the BIO of OpenSSL can tell the kernel about the keys. There is nothing to collect then. */
		result = SSL_set_fd(conn->ssl, fd) == 1 ? 0 : rockets_failed();
	} else {
		BIO *bio = BIO_new(rockets_bio);
		if (bio) {
			BIO_set_data(bio, conn);
			SSL_set_bio(conn->ssl, bio, bio);
			conn->fd = fd;
			conn->eof = false;
		} else {
			result = rockets_failed();
		}
	}
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

/* SSL_accept() or SSL_connect() */
static int rockets_ssl_handshake(rockets_ssl *conn, int (*handshake)(SSL *))
{
	conn->collect = true;
	int result = handshake(conn->ssl);
	if (result != 1) {
		rockets_ssl_failed(conn, result);
		rockets_ssl_flush(conn);   /* the peer should know why */
		return -1;
	}
	return rockets_ssl_flush(conn) ? 0 : rockets_flush_failed(conn);
}

PHP_FUNCTION(rockets_SSL_accept)
{
	zend_long handle;
	rockets_ssl *conn;
	int result = -1;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	if (rockets_ssl_ready(conn)) {
		if (SSL_in_before(conn->ssl) && conn->ctx->verify >= 0) {
			SSL_set_verify(conn->ssl, conn->ctx->verify, NULL);
		}
		result = rockets_ssl_handshake(conn, SSL_accept);
	}
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

/* Whom the client wants to talk to: what it tells the server, and what the certificate has to say. */
static bool rockets_ssl_set_peer(rockets_ssl *conn, const char *host)
{
	SSL *ssl = conn->ssl;

	SSL_set_verify(ssl, conn->ctx->verify >= 0 ? conn->ctx->verify : SSL_VERIFY_PEER, NULL);
	SSL_set_hostflags(ssl, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
	if (X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(ssl), host) == 1) {
		return true;           /* an IP address is not sent */
	}
	ERR_clear_error();
#if OPENSSL_VERSION_NUMBER >= 0x40000000L
	return SSL_set1_dnsname(ssl, host) == 1 && SSL_set_tlsext_host_name(ssl, host) == 1;
#else
	return SSL_set1_host(ssl, host) == 1 && SSL_set_tlsext_host_name(ssl, host) == 1;
#endif
}

PHP_FUNCTION(rockets_SSL_connect)
{
	zend_long handle;
	char *host;
	size_t host_len;
	rockets_ssl *conn;
	int result = -1;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_PATH(host, host_len)
	ZEND_PARSE_PARAMETERS_END();

	if (host_len == 0) {
		/* OpenSSL would accept any name then. */
		zend_argument_value_error(2, "must not be empty");
		RETURN_THROWS();
	}
	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	if (rockets_ssl_ready(conn)) {
		if (SSL_in_before(conn->ssl) && !rockets_ssl_set_peer(conn, host)) {
			result = rockets_failed();
		} else {
			result = rockets_ssl_handshake(conn, SSL_connect);
		}
	}
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

PHP_FUNCTION(rockets_SSL_read)
{
	zend_long handle, length = ROCKETS_RECORD;
	char buffer[ROCKETS_RECORD];
	rockets_ssl *conn;
	size_t received = 0;
	bool ok = false;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(length)
	ZEND_PARSE_PARAMETERS_END();

	if (length < 1) {
		zend_argument_value_error(2, "must be greater than 0");
		RETURN_THROWS();
	}
	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	if (rockets_ssl_ready(conn)) {
		/* One record is the most that OpenSSL returns. */
		int result = SSL_read_ex(conn->ssl, buffer, MIN((size_t) length, sizeof(buffer)), &received);
		ok = result == 1;
		if (!ok) {
			rockets_ssl_failed(conn, result);
			received = 0;
			ok = conn->error == SSL_ERROR_ZERO_RETURN;
		}
	}
	rockets_leave(entry, true);
	if (!ok) {
		RETURN_LONG(-1);
	}
	RETURN_STRINGL_FAST(buffer, received);
}

/* Returns false if it cannot send everything now. *sent grows by what has been sent.
 *
 * What is encrypted cannot be taken back. If the socket does not accept all of it, the rest stays in
 * "out", but PHP is told that these bytes have not been sent. So it waits until the socket can be
 * written, and passes them again. Then only what is in "out" is sent and they are skipped. */
static bool rockets_ssl_send(rockets_ssl *conn, const char *data, size_t len, size_t *sent)
{
	if (UNEXPECTED(conn->out) && !rockets_ssl_flush(conn)) {
		rockets_flush_failed(conn);
		return false;
	}
	size_t skip = MIN(conn->taken, len);
	conn->taken -= skip;
	data += skip;
	len -= skip;
	*sent += skip;

	while (len) {
		conn->collect = ROCKETS_COLLECT_DATA && len > ROCKETS_RECORD; /* never copy a single record */
		do {
			size_t written = 0;
			int result = SSL_write_ex(conn->ssl, data, len, &written); /* one record */
			if (result != 1) {
				rockets_ssl_failed(conn, result);
				rockets_ssl_flush(conn);
				return false;
			}
			data += written;
			len -= written;
			*sent += written;
			if (conn->out) {
				conn->out_data += written;
			}
		} while (len && conn->collect && conn->out_len <= ROCKETS_OUT_SIZE - ROCKETS_RECORD_MAX);

		if (!rockets_ssl_flush(conn)) {
			conn->taken = conn->out_data;
			*sent -= conn->taken;
			rockets_flush_failed(conn);
			return false;
		}
	}
	return true;
}

PHP_FUNCTION(rockets_SSL_write)
{
	zend_long handle;
	zend_string *data;
	rockets_ssl *conn;
	size_t sent = 0;
	bool ok = false;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(handle)
		Z_PARAM_STR(data)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	if (rockets_ssl_ready(conn)) {
		ok = rockets_ssl_send(conn, ZSTR_VAL(data), ZSTR_LEN(data), &sent);
	}
	rockets_leave(entry, true);
	/* If only a part could be sent, the next call will report why. */
	RETURN_LONG(ok || sent ? (zend_long) sent : -1);
}

PHP_FUNCTION(rockets_SSL_sendfile)
{
	zend_long handle, offset = 0, length = 0;
	char *path;
	size_t path_len, sent = 0;
	rockets_ssl *conn;
	bool ok = false;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_LONG(handle)
		Z_PARAM_PATH(path, path_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(offset)
		Z_PARAM_LONG(length)
	ZEND_PARSE_PARAMETERS_END();

	int file = rockets_open_part(path, offset, &length, 3);
	if (file < 0) {
		if (!EG(exception)) {
			rockets_failed_sys(rockets_error);
		}
		RETURN_LONG(-1);
	}
	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		close(file);
		RETURN_THROWS();
	}
	if (rockets_ssl_ready(conn)) {
		char *buffer = pemalloc(ROCKETS_BATCH, 1);
		ok = true;
		while (ok && (zend_long) sent < length) {
			ssize_t part = pread(file, buffer, (size_t) MIN(length - (zend_long) sent, ROCKETS_BATCH),
				(off_t) (offset + (zend_long) sent));
			if (part < 0 && errno == EINTR) {
				continue;
			}
			if (part < 0) {
				rockets_failed_sys(errno);
				ok = false;
			} else if (part == 0) {
				break;         /* the file has become shorter */
			} else {
				ok = rockets_ssl_send(conn, buffer, (size_t) part, &sent);
			}
		}
		free(buffer);
	}
	rockets_leave(entry, true);
	close(file);
	RETURN_LONG(ok || sent ? (zend_long) sent : -1);
}

PHP_FUNCTION(rockets_SSL_has_pending)
{
	zend_long handle;
	rockets_ssl *conn;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	bool pending = !conn->broken && SSL_has_pending(conn->ssl);
	rockets_leave(entry, true);
	RETURN_BOOL(pending);
}

PHP_FUNCTION(rockets_SSL_shutdown)
{
	zend_long handle;
	rockets_ssl *conn;
	int result = -1;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	if (rockets_ssl_ready(conn)) {
		/* 0 means that the peer has not answered yet. Nobody has to wait for that, a second call would. */
		result = SSL_get_shutdown(conn->ssl) & SSL_SENT_SHUTDOWN ? 0 : SSL_shutdown(conn->ssl);
		if (result < 0) {
			rockets_ssl_failed(conn, result);
		} else {
			result = rockets_ssl_flush(conn) ? 0 : rockets_flush_failed(conn);
		}
	}
	rockets_leave(entry, true);
	RETURN_LONG(result);
}

PHP_FUNCTION(rockets_SSL_get_error)
{
	zend_long handle;
	rockets_ssl *conn;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	int error = conn->error;
	rockets_leave(entry, true);
	RETURN_LONG(error);
}

PHP_FUNCTION(rockets_SSL_get_info)
{
	zend_long handle;
	rockets_ssl *conn;
	const char *group = NULL;
	const unsigned char *alpn;
	unsigned int alpn_len;
	unsigned char alpn_copy[256];
	char host[256] = "";

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(handle)
	ZEND_PARSE_PARAMETERS_END();

	rockets_entry *entry = rockets_enter_ssl(handle, &conn);
	if (entry == NULL) {
		RETURN_THROWS();
	}
	/* Copies, because the array can only be created after rockets_leave(). The other strings are constants. */
	const char *version = SSL_get_version(conn->ssl);
	const char *cipher = SSL_get_cipher_name(conn->ssl);
#if OPENSSL_VERSION_NUMBER >= 0x30200000L
	group = SSL_is_init_finished(conn->ssl) ? SSL_get0_group_name(conn->ssl) : NULL;
#endif
	SSL_get0_alpn_selected(conn->ssl, &alpn, &alpn_len);
	alpn_len = MIN(alpn_len, sizeof(alpn_copy));
	if (alpn_len) {
		memcpy(alpn_copy, alpn, alpn_len);
	}
	const char *name = SSL_get_servername(conn->ssl, TLSEXT_NAMETYPE_host_name);
	if (name) {
		strlcpy(host, name, sizeof(host));
	}
	bool resumed = SSL_session_reused(conn->ssl);
	rockets_leave(entry, true);

	array_init_size(return_value, 6);
	add_assoc_string(return_value, "version", version);
	add_assoc_string(return_value, "cipher", cipher);
	add_assoc_string(return_value, "group", group ? group : "");
	add_assoc_stringl(return_value, "alpn", (char *) alpn_copy, alpn_len);
	add_assoc_string(return_value, "host", host);
	add_assoc_bool(return_value, "resumed", resumed);
}
/* }}} */

/* {{{ start and end of the module */
bool rockets_ssl_startup(void)
{
	rockets_ctx_index = SSL_CTX_get_ex_new_index(0, NULL, NULL, NULL, rockets_ctx_dtor);
	rockets_bio = BIO_meth_new(BIO_get_new_index() | BIO_TYPE_SOURCE_SINK, "rockets");
	return rockets_ctx_index >= 0 && rockets_bio
		&& BIO_meth_set_write_ex(rockets_bio, rockets_bio_write)
		&& BIO_meth_set_read_ex(rockets_bio, rockets_bio_read)
		&& BIO_meth_set_ctrl(rockets_bio, rockets_bio_ctrl)
		&& BIO_meth_set_create(rockets_bio, rockets_bio_create);
}

/* Frees what PHP has left behind. There is only one thread now. */
void rockets_ssl_shutdown(void)
{
	for (uint32_t i = 0; i < rockets_table_size; i++) {
		rockets_entry *entry = rockets_entry_at(i);
		uint64_t kind = atomic_load_explicit(&entry->state, memory_order_acquire) & ROCKETS_ENTRY_KIND(3);
		if (kind == ROCKETS_ENTRY_KIND(ROCKETS_SSL)) {
			rockets_ssl_destroy(entry->data);
		} else if (kind == ROCKETS_ENTRY_KIND(ROCKETS_CTX)) {
			SSL_CTX_free(((rockets_ctx *) entry->data)->ssl_ctx);
		}
	}
	for (uint32_t i = 0; i < ROCKETS_BLOCKS; i++) {
		free(atomic_exchange(&rockets_blocks[i], NULL));
	}
	rockets_table_size = rockets_first_free = 0;
	BIO_meth_free(rockets_bio);
	CRYPTO_free_ex_index(CRYPTO_EX_INDEX_SSL_CTX, rockets_ctx_index);
}

const char *rockets_ssl_version(void)
{
	return OpenSSL_version(OPENSSL_VERSION);
}
/* }}} */
