/**
 * rockets.c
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
 * The module and the functions for plain sockets.
 *
 * Every function does one system call and nothing around it that could be measured: a system call
 * for a socket takes a thousand nanoseconds and more, the way there from PHP about twenty. What makes a
 * program faster is therefore to do more with one call. That is what rockets_sendv(),
 * rockets_sendfile() and the pollers in poll.c are for.
 */

#include "php_rockets.h"
#ifdef HAVE_ROCKETS_SSL
# include <openssl/ssl.h>
#endif
#include "rockets_arginfo.h"

#include "ext/standard/info.h"
#include "main/fopen_wrappers.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <unistd.h>
#ifdef __linux__
# include <sys/sendfile.h>
#endif

/* Up to this size data is received on the stack and copied into a string that fits. */
#define ROCKETS_STACK_BUFFER 16384
/* The most that Linux and macOS accept in one call. */
#define ROCKETS_MAX_PARTS 1024

_Thread_local int rockets_error;

/* {{{ helpers, see php_rockets.h */
ZEND_COLD bool rockets_int_error(uint32_t arg)
{
	zend_argument_value_error(arg, "must be between %d and %d", INT_MIN, INT_MAX);
	return false;
}

bool rockets_strings_only(const HashTable *list, uint32_t arg)
{
	zval *item;

	ZEND_HASH_FOREACH_VAL(list, item) {
		ZVAL_DEREF(item);
		if (Z_TYPE_P(item) != IS_STRING) {
			zend_argument_type_error(arg, "must contain only strings, %s given", zend_zval_value_name(item));
			return false;
		}
	} ZEND_HASH_FOREACH_END();
	return true;
}

int rockets_open_part(const char *path, zend_long offset, zend_long *length, uint32_t offset_arg)
{
	struct stat st;
	int fd;

	if (offset < 0) {
		zend_argument_value_error(offset_arg, "must be greater than or equal to 0");
		return -1;
	}
	if (*length < 0) {
		zend_argument_value_error(offset_arg + 1, "must be greater than or equal to 0");
		return -1;
	}
	if (php_check_open_basedir(path)) {
		rockets_error = EPERM;
		return -1;
	}
	/* O_NONBLOCK: opening a FIFO would wait for a writer. It changes nothing for files. */
	fd = VCWD_OPEN(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
	if (fd < 0) {
		rockets_error = errno;
		return -1;
	}
	if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
		rockets_error = EINVAL;
		close(fd);
		return -1;
	}
	zend_long rest = offset < st.st_size ? (zend_long) st.st_size - offset : 0;
	if (*length == 0 || *length > rest) {
		*length = rest;
	}
	return fd;
}
/* }}} */

/* {{{ rockets_test(), rockets_errno() */
PHP_FUNCTION(rockets_test)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_LONG(1234);
}

PHP_FUNCTION(rockets_errno)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_LONG(rockets_error);
}
/* }}} */

/* {{{ creating, connecting and closing sockets */

/* What the system cannot do while it creates a descriptor. */
#ifndef HAVE_ACCEPT4
static void rockets_prepare(int fd, bool blocking)
{
	int nonblocking = !blocking;

	fcntl(fd, F_SETFD, FD_CLOEXEC);
	/* In both cases: here a connection inherits the mode of the listening socket. */
	ioctl(fd, FIONBIO, &nonblocking);
}
#endif

PHP_FUNCTION(rockets_socket)
{
	zend_long arg_domain, arg_type, arg_protocol = 0;
	int domain, type, protocol;

	ZEND_PARSE_PARAMETERS_START(2, 3)
		Z_PARAM_LONG(arg_domain)
		Z_PARAM_LONG(arg_type)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(arg_protocol)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_domain, 1, &domain) || !rockets_int(arg_type, 2, &type)
	 || !rockets_int(arg_protocol, 3, &protocol)) {
		RETURN_THROWS();
	}

#ifdef SOCK_CLOEXEC
	int fd = socket(domain, type | SOCK_CLOEXEC, protocol);
#else
	int fd = socket(domain, type, protocol);
	if (fd >= 0) {
		fcntl(fd, F_SETFD, FD_CLOEXEC);
	}
#endif
	ROCKETS_RETURN(fd);
}

/* Parameters of rockets_bind() and rockets_connect(). Returns the length of the address, 0 after an exception. */
static socklen_t rockets_address(INTERNAL_FUNCTION_PARAMETERS, int *fd, struct sockaddr_storage *address)
{
	zend_long arg_fd, port, family = AF_INET;
	char *ip;
	size_t ip_len;

	ZEND_PARSE_PARAMETERS_START(3, 4)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_PATH(ip, ip_len)
		Z_PARAM_LONG(port)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(family)
	ZEND_PARSE_PARAMETERS_END_EX(return 0);

	if (!rockets_int(arg_fd, 1, fd)) {
		return 0;
	}
	if (port < 0 || port > 65535) {
		zend_argument_value_error(3, "must be between 0 and 65535");
		return 0;
	}

	memset(address, 0, sizeof(*address));
	if (family == AF_INET) {
		struct sockaddr_in *in = (struct sockaddr_in *) address;
		in->sin_family = AF_INET;
		in->sin_port = htons((uint16_t) port);
		if (inet_pton(AF_INET, ip, &in->sin_addr) != 1) {
			zend_argument_value_error(2, "must be a valid IPv4 address");
			return 0;
		}
		return sizeof(*in);
	}
	if (family == AF_INET6) {
		struct sockaddr_in6 *in6 = (struct sockaddr_in6 *) address;
		in6->sin6_family = AF_INET6;
		in6->sin6_port = htons((uint16_t) port);
		if (inet_pton(AF_INET6, ip, &in6->sin6_addr) != 1) {
			zend_argument_value_error(2, "must be a valid IPv6 address");
			return 0;
		}
		return sizeof(*in6);
	}
	zend_argument_value_error(4, "must be either AF_INET or AF_INET6");
	return 0;
}

PHP_FUNCTION(rockets_bind)
{
	struct sockaddr_storage address;
	int fd;
	socklen_t len = rockets_address(INTERNAL_FUNCTION_PARAM_PASSTHRU, &fd, &address);

	if (len == 0) {
		RETURN_THROWS();
	}
	ROCKETS_RETURN(bind(fd, (struct sockaddr *) &address, len));
}

PHP_FUNCTION(rockets_connect)
{
	struct sockaddr_storage address;
	int fd;
	socklen_t len = rockets_address(INTERNAL_FUNCTION_PARAM_PASSTHRU, &fd, &address);

	if (len == 0) {
		RETURN_THROWS();
	}
	ROCKETS_RETURN(connect(fd, (struct sockaddr *) &address, len));
}

static void rockets_name(INTERNAL_FUNCTION_PARAMETERS, int (*name)(int, struct sockaddr *, socklen_t *))
{
	struct sockaddr_storage address;
	socklen_t len = sizeof(address);
	char ip[INET6_ADDRSTRLEN];
	zend_long arg_fd;
	uint16_t port;
	int fd;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(arg_fd)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd)) {
		RETURN_THROWS();
	}

	if (name(fd, (struct sockaddr *) &address, &len) != 0) {
		ROCKETS_RETURN(-1);
	}
	if (address.ss_family == AF_INET) {
		const struct sockaddr_in *in = (const struct sockaddr_in *) &address;
		inet_ntop(AF_INET, &in->sin_addr, ip, sizeof(ip));
		port = ntohs(in->sin_port);
	} else if (address.ss_family == AF_INET6) {
		const struct sockaddr_in6 *in6 = (const struct sockaddr_in6 *) &address;
		inet_ntop(AF_INET6, &in6->sin6_addr, ip, sizeof(ip));
		port = ntohs(in6->sin6_port);
	} else {
		errno = EAFNOSUPPORT;
		ROCKETS_RETURN(-1);
	}
	array_init_size(return_value, 2);
	add_next_index_string(return_value, ip);
	add_next_index_long(return_value, port);
}

PHP_FUNCTION(rockets_getsockname)
{
	rockets_name(INTERNAL_FUNCTION_PARAM_PASSTHRU, getsockname);
}

PHP_FUNCTION(rockets_getpeername)
{
	rockets_name(INTERNAL_FUNCTION_PARAM_PASSTHRU, getpeername);
}

PHP_FUNCTION(rockets_listen)
{
	zend_long arg_fd, arg_backlog = 0;
	int fd, backlog;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(arg_backlog)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd) || !rockets_int(arg_backlog, 2, &backlog)) {
		RETURN_THROWS();
	}

	ROCKETS_RETURN(listen(fd, backlog > 0 ? backlog : 128));
}

PHP_FUNCTION(rockets_accept)
{
	zend_long arg_fd;
	bool blocking = true;
	int fd;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_OPTIONAL
		Z_PARAM_BOOL(blocking)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd)) {
		RETURN_THROWS();
	}

#ifdef HAVE_ACCEPT4
	int connection = accept4(fd, NULL, NULL, SOCK_CLOEXEC | (blocking ? 0 : SOCK_NONBLOCK));
#else
	int connection = accept(fd, NULL, NULL);
	if (connection >= 0) {
		rockets_prepare(connection, blocking);
	}
#endif
	ROCKETS_RETURN(connection);
}

PHP_FUNCTION(rockets_close)
{
	zend_long arg_fd;
	int fd;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(arg_fd)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd)) {
		RETURN_THROWS();
	}

	ROCKETS_RETURN(close(fd));
}

PHP_FUNCTION(rockets_shutdown)
{
	zend_long arg_fd, how = SHUT_RDWR;
	int fd;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(how)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd)) {
		RETURN_THROWS();
	}
	if (how < 0 || how > 2) {
		zend_argument_value_error(2, "must be between 0 and 2");
		RETURN_THROWS();
	}

	ROCKETS_RETURN(shutdown(fd, (int) how));
}
/* }}} */

/* {{{ options */
PHP_FUNCTION(rockets_set_blocking)
{
	zend_long arg_fd;
	bool blocking;
	int fd;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_BOOL(blocking)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd)) {
		RETURN_THROWS();
	}

	int nonblocking = !blocking;
	ROCKETS_RETURN(ioctl(fd, FIONBIO, &nonblocking));
}

static zend_always_inline bool rockets_is_timeout(int level, int option)
{
	return level == SOL_SOCKET && (option == SO_RCVTIMEO || option == SO_SNDTIMEO);
}

PHP_FUNCTION(rockets_setsockopt)
{
	zend_long arg_fd, arg_level, arg_option, arg_value;
	int fd, level, option, value;

	ZEND_PARSE_PARAMETERS_START(4, 4)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_LONG(arg_level)
		Z_PARAM_LONG(arg_option)
		Z_PARAM_LONG(arg_value)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd) || !rockets_int(arg_level, 2, &level)
	 || !rockets_int(arg_option, 3, &option) || !rockets_int(arg_value, 4, &value)) {
		RETURN_THROWS();
	}

	if (rockets_is_timeout(level, option)) {
		if (value < 0) {
			zend_argument_value_error(4, "must be greater than or equal to 0");
			RETURN_THROWS();
		}
		struct timeval tv = {.tv_sec = value / 1000, .tv_usec = value % 1000 * 1000};
		ROCKETS_RETURN(setsockopt(fd, level, option, &tv, sizeof(tv)));
	}
	ROCKETS_RETURN(setsockopt(fd, level, option, &value, sizeof(value)));
}

PHP_FUNCTION(rockets_getsockopt)
{
	zend_long arg_fd, arg_level, arg_option;
	int fd, level, option, value = 0;
	socklen_t len;

	ZEND_PARSE_PARAMETERS_START(3, 3)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_LONG(arg_level)
		Z_PARAM_LONG(arg_option)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd) || !rockets_int(arg_level, 2, &level)
	 || !rockets_int(arg_option, 3, &option)) {
		RETURN_THROWS();
	}

	if (rockets_is_timeout(level, option)) {
		struct timeval tv = {0};
		len = sizeof(tv);
		if (getsockopt(fd, level, option, &tv, &len) != 0) {
			ROCKETS_RETURN(-1);
		}
		RETURN_LONG((zend_long) tv.tv_sec * 1000 + tv.tv_usec / 1000);
	}
	len = sizeof(value);
	if (getsockopt(fd, level, option, &value, &len) != 0) {
		ROCKETS_RETURN(-1);
	}
	RETURN_LONG(value);
}
/* }}} */

/* {{{ transfer */
PHP_FUNCTION(rockets_recv)
{
	zend_long arg_fd, length = 128, arg_flags = 0;
	int fd, flags;

	ZEND_PARSE_PARAMETERS_START(1, 3)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(length)
		Z_PARAM_LONG(arg_flags)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd) || !rockets_int(arg_flags, 3, &flags)) {
		RETURN_THROWS();
	}
	if (length < 1 || length > INT_MAX) {
		zend_argument_value_error(2, "must be between 1 and %d", INT_MAX);
		RETURN_THROWS();
	}

	char stack[ROCKETS_STACK_BUFFER];
	zend_string *string = NULL;
	char *buffer = stack;
	if (length > ROCKETS_STACK_BUFFER) {
		string = zend_string_alloc((size_t) length, false);
		buffer = ZSTR_VAL(string);
	}
	if (UNEXPECTED(flags)) {
		/* MSG_TRUNC reports bytes that were never written. PHP must not see what was there before. */
		memset(buffer, 0, (size_t) length);
	}

	ssize_t received = recv(fd, buffer, (size_t) length, flags);
	if (UNEXPECTED(received < 0)) {
		rockets_error = errno;
		if (string) {
			zend_string_efree(string);
		}
		RETURN_LONG(-1);
	}
	received = MIN(received, (ssize_t) length); /* MSG_TRUNC again: length of the whole datagram */
	if (string == NULL) {
		RETURN_STRINGL_FAST(buffer, (size_t) received);
	}
	if (received < length) {
		string = zend_string_truncate(string, (size_t) received, false);
	}
	ZSTR_VAL(string)[received] = '\0';
	RETURN_STR(string);
}

PHP_FUNCTION(rockets_send)
{
	zend_long arg_fd, arg_flags = 0;
	zend_string *data;
	int fd, flags;

	ZEND_PARSE_PARAMETERS_START(2, 3)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_STR(data)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(arg_flags)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd) || !rockets_int(arg_flags, 3, &flags)) {
		RETURN_THROWS();
	}

	ROCKETS_RETURN(send(fd, ZSTR_VAL(data), ZSTR_LEN(data), flags));
}

PHP_FUNCTION(rockets_sendv)
{
	zend_long arg_fd, arg_flags = 0;
	struct iovec parts[ROCKETS_MAX_PARTS];
	struct msghdr message = {0};
	HashTable *list;
	zval *item;
	int fd, flags;

	ZEND_PARSE_PARAMETERS_START(2, 3)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_ARRAY_HT(list)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(arg_flags)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd) || !rockets_strings_only(list, 2) || !rockets_int(arg_flags, 3, &flags)) {
		RETURN_THROWS();
	}

	size_t count = 0;
	ZEND_HASH_FOREACH_VAL(list, item) {
		ZVAL_DEREF(item);
		if (Z_STRLEN_P(item) == 0) {
			continue;
		}
		if (count == ROCKETS_MAX_PARTS) {
			break; /* the caller sees from the result that something is left */
		}
		parts[count].iov_base = Z_STRVAL_P(item);
		parts[count++].iov_len = Z_STRLEN_P(item);
	} ZEND_HASH_FOREACH_END();
	if (count == 0) {
		RETURN_LONG(0); /* an error on macOS otherwise */
	}
	message.msg_iov = parts;
	message.msg_iovlen = count;

	ROCKETS_RETURN(sendmsg(fd, &message, flags));
}

PHP_FUNCTION(rockets_sendfile)
{
	zend_long arg_fd, offset = 0, length = 0;
	char *path;
	size_t path_len;
	int fd;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_PATH(path, path_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(offset)
		Z_PARAM_LONG(length)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_fd, 1, &fd)) {
		RETURN_THROWS();
	}

	int file = rockets_open_part(path, offset, &length, 3);
	if (file < 0) {
		RETURN_LONG(-1);
	}
	if (length == 0) {
		close(file);
		RETURN_LONG(0);
	}
#ifdef __linux__
	off_t position = (off_t) offset;
	ssize_t sent = sendfile(fd, file, &position, (size_t) length);
#else
	off_t len = (off_t) length;
	ssize_t sent = sendfile(file, fd, (off_t) offset, &len, NULL, 0);
	/* An interrupted call, or one that does not block, reports here what it has sent. */
	if (sent == 0 || ((errno == EAGAIN || errno == EINTR) && len > 0)) {
		sent = (ssize_t) len;
	}
#endif
	if (sent < 0) {
		rockets_error = errno; /* before close() changes it */
	}
	close(file);
	RETURN_LONG(sent);
}
/* }}} */

/* {{{ module */
PHP_MINIT_FUNCTION(rockets)
{
	register_rockets_symbols(module_number);
#ifdef HAVE_ROCKETS_SSL
	if (!rockets_ssl_startup()) {
		return FAILURE;
	}
#endif
	return SUCCESS;
}

PHP_MSHUTDOWN_FUNCTION(rockets)
{
#ifdef HAVE_ROCKETS_SSL
	rockets_ssl_shutdown();
#endif
	return SUCCESS;
}

PHP_MINFO_FUNCTION(rockets)
{
	php_info_print_table_start();
	php_info_print_table_row(2, "rockets support", "enabled");
	php_info_print_table_row(2, "Version", PHP_ROCKETS_VERSION);
#ifdef HAVE_ROCKETS_SSL
	php_info_print_table_row(2, "TLS", rockets_ssl_version());
#else
	php_info_print_table_row(2, "TLS", "disabled");
#endif
	php_info_print_table_end();
}

zend_module_entry rockets_module_entry = {
	STANDARD_MODULE_HEADER,
	"rockets",
	ext_functions,
	PHP_MINIT(rockets),
	PHP_MSHUTDOWN(rockets),
	NULL,
	NULL,
	PHP_MINFO(rockets),
	PHP_ROCKETS_VERSION,
	STANDARD_MODULE_PROPERTIES
};

#ifdef COMPILE_DL_ROCKETS
ZEND_GET_MODULE(rockets)
#endif
/* }}} */
