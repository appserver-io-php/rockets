/**
 * php_rockets.h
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

#ifndef PHP_ROCKETS_H
#define PHP_ROCKETS_H

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"

#include <errno.h>
#include <stdbool.h>

/* Files:
 *   rockets.stub.php   the API with its documentation, source of rockets_arginfo.h
 *   rockets.c          the module and the functions for plain sockets
 *   poll.c             epoll and kqueue
 *   ssl.c              TLS with OpenSSL
 *
 * Rules:
 *   - A socket is nothing but its descriptor. There is no object and no table of sockets, so all
 *     threads can use all of them. Only TLS needs memory of its own, see ssl.c.
 *   - A system call that fails returns -1 to PHP and leaves its reason in rockets_error.
 *   - No warnings. Arguments that can never work throw a ValueError.
 */

extern zend_module_entry rockets_module_entry;
#define phpext_rockets_ptr &rockets_module_entry

#define PHP_ROCKETS_VERSION "1.0.0"

/* errno of the last failure of this thread. errno itself does not survive what the engine does
 * between two calls. */
extern _Thread_local int rockets_error;

/* Returns the result of a system call to PHP. */
#define ROCKETS_RETURN(result) do { \
		zend_long _result = (zend_long) (result); \
		if (UNEXPECTED(_result < 0)) { \
			rockets_error = errno; \
			_result = -1; \
		} \
		RETURN_LONG(_result); \
	} while (0)

/* System calls take an int, PHP has 64 bit. Without a check 4294967296 would be descriptor 0.
 * Throws and returns false if the value does not fit. */
bool rockets_int_error(uint32_t arg);

static zend_always_inline bool rockets_int(zend_long value, uint32_t arg, int *result)
{
	*result = (int) value;
	return EXPECTED(*result == value) || rockets_int_error(arg);
}

/* Opens a file and determines which part of it has to be sent. *length is 0 for "up to the end" and
 * never reaches beyond it afterwards. Returns the descriptor, or -1 with rockets_error or an exception. */
int rockets_open_part(const char *path, zend_long offset, zend_long *length, uint32_t offset_arg);

/* A list of strings as argument, throws if there is anything else in it. */
bool rockets_strings_only(const HashTable *list, uint32_t arg);

/* poll.c */
#define ROCKETS_POLL_IN      1
#define ROCKETS_POLL_OUT     2
#define ROCKETS_POLL_HUP     4
#define ROCKETS_POLL_ONESHOT 8
#define ROCKETS_POLL_EDGE    16

/* ssl.c */
#ifdef HAVE_ROCKETS_SSL
bool rockets_ssl_startup(void);
void rockets_ssl_shutdown(void);
const char *rockets_ssl_version(void);
#endif

#endif /* PHP_ROCKETS_H */
