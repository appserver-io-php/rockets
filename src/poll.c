/**
 * poll.c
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
 * Pollers: epoll on Linux, kqueue on macOS and the BSDs.
 *
 * select() and poll() get the list of all descriptors with every call and look at each of them.
 * A poller keeps the list in the kernel and returns only those that are ready, so its costs do not
 * depend on the number of idle connections. The two systems differ in some points, this is what
 * PHP sees on both:
 *
 *   - One entry per descriptor. kqueue has two filters, reading and writing; their events are merged.
 *   - Setting an entry replaces the previous one, removing a missing one is no error.
 *   - ONESHOT means one event for one thread. With kqueue that is only true for one filter, so it
 *     cannot be combined with both directions.
 */

#include "php_rockets.h"

#include <limits.h>
#include <unistd.h>

#if defined(HAVE_SYS_EPOLL_H)
# include <sys/epoll.h>
typedef struct epoll_event rockets_event;
#elif defined(HAVE_SYS_EVENT_H)
# include <sys/types.h>
# include <sys/event.h>
# include <sys/time.h>
typedef struct kevent rockets_event;
#else
# error "rockets needs epoll or kqueue"
#endif

#define ROCKETS_MAX_EVENTS 1024

PHP_FUNCTION(rockets_poll_create)
{
	ZEND_PARSE_PARAMETERS_NONE();

#ifdef HAVE_SYS_EPOLL_H
	ROCKETS_RETURN(epoll_create1(EPOLL_CLOEXEC));
#else
	ROCKETS_RETURN(kqueue());
#endif
}

#ifdef HAVE_SYS_EPOLL_H
static int rockets_poll_change(int poll, int fd, int events)
{
	struct epoll_event event = {.data.fd = fd};

	if (events == 0) {
		int result = epoll_ctl(poll, EPOLL_CTL_DEL, fd, &event);
		return result != 0 && errno == ENOENT ? 0 : result;
	}
	event.events = EPOLLRDHUP;
	if (events & ROCKETS_POLL_IN)      event.events |= EPOLLIN;
	if (events & ROCKETS_POLL_OUT)     event.events |= EPOLLOUT;
	if (events & ROCKETS_POLL_ONESHOT) event.events |= EPOLLONESHOT;
	if (events & ROCKETS_POLL_EDGE)    event.events |= EPOLLET;

	/* Entries with ONESHOT are usually set again, others are usually new. The second attempt is for the rest. */
	bool known = events & ROCKETS_POLL_ONESHOT;
	int result = epoll_ctl(poll, known ? EPOLL_CTL_MOD : EPOLL_CTL_ADD, fd, &event);
	if (result != 0 && errno == (known ? ENOENT : EEXIST)) {
		result = epoll_ctl(poll, known ? EPOLL_CTL_ADD : EPOLL_CTL_MOD, fd, &event);
	}
	return result;
}
#else
static int rockets_poll_change(int poll, int fd, int events)
{
	/* EV_RECEIPT: report the result of each change instead of waiting events. */
	int flags = EV_ADD | EV_RECEIPT
		| (events & ROCKETS_POLL_ONESHOT ? EV_ONESHOT : 0) | (events & ROCKETS_POLL_EDGE ? EV_CLEAR : 0);
	struct kevent changes[2], results[2];

	EV_SET(&changes[0], fd, EVFILT_READ, events & ROCKETS_POLL_IN ? flags : EV_DELETE | EV_RECEIPT, 0, 0, NULL);
	EV_SET(&changes[1], fd, EVFILT_WRITE, events & ROCKETS_POLL_OUT ? flags : EV_DELETE | EV_RECEIPT, 0, 0, NULL);
	int count = kevent(poll, changes, 2, results, 2, NULL);
	if (count < 0) {
		return -1;
	}
	for (int i = 0; i < count; i++) {
		bool wanted = events & (results[i].filter == EVFILT_READ ? ROCKETS_POLL_IN : ROCKETS_POLL_OUT);
		if (results[i].data != 0 && (wanted || results[i].data != ENOENT)) {
			errno = (int) results[i].data;
			return -1;
		}
	}
	return 0;
}
#endif

PHP_FUNCTION(rockets_poll_set)
{
	zend_long arg_poll, arg_fd, events;
	int poll, fd;

	ZEND_PARSE_PARAMETERS_START(3, 3)
		Z_PARAM_LONG(arg_poll)
		Z_PARAM_LONG(arg_fd)
		Z_PARAM_LONG(events)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_poll, 1, &poll) || !rockets_int(arg_fd, 2, &fd)) {
		RETURN_THROWS();
	}
	const int both = ROCKETS_POLL_IN | ROCKETS_POLL_OUT;
	if ((events & ~(both | ROCKETS_POLL_ONESHOT | ROCKETS_POLL_EDGE)) || (events && !(events & both))) {
		zend_argument_value_error(3, "must be 0 or ROCKETS_POLL_IN and/or ROCKETS_POLL_OUT, "
			"optionally with ROCKETS_POLL_ONESHOT or ROCKETS_POLL_EDGE");
		RETURN_THROWS();
	}
	if ((events & ROCKETS_POLL_ONESHOT) && (events & both) == both) {
		zend_argument_value_error(3, "must contain only one direction with ROCKETS_POLL_ONESHOT");
		RETURN_THROWS();
	}

	ROCKETS_RETURN(rockets_poll_change(poll, fd, (int) events));
}

PHP_FUNCTION(rockets_poll_wait)
{
	zend_long arg_poll, arg_timeout = -1, max = 256;
	rockets_event ready[ROCKETS_MAX_EVENTS];
	int poll, timeout;

	ZEND_PARSE_PARAMETERS_START(1, 3)
		Z_PARAM_LONG(arg_poll)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(arg_timeout)
		Z_PARAM_LONG(max)
	ZEND_PARSE_PARAMETERS_END();

	if (!rockets_int(arg_poll, 1, &poll) || !rockets_int(arg_timeout, 2, &timeout)) {
		RETURN_THROWS();
	}
	if (max < 1 || max > ROCKETS_MAX_EVENTS) {
		zend_argument_value_error(3, "must be between 1 and %d", ROCKETS_MAX_EVENTS);
		RETURN_THROWS();
	}

#ifdef HAVE_SYS_EPOLL_H
	int count = epoll_wait(poll, ready, (int) max, timeout < 0 ? -1 : timeout);
#else
	struct timespec limit = {.tv_sec = timeout / 1000, .tv_nsec = timeout % 1000 * 1000000L};
	int count = kevent(poll, NULL, 0, ready, (int) max, timeout < 0 ? NULL : &limit);
#endif
	if (count < 0) {
		ROCKETS_RETURN(-1);
	}
	if (count == 0) {
		RETURN_EMPTY_ARRAY();
	}

	array_init_size(return_value, (uint32_t) count);
	zend_hash_real_init_mixed(Z_ARRVAL_P(return_value));
	for (int i = 0; i < count; i++) {
		zend_long events = 0;
		zval value;
#ifdef HAVE_SYS_EPOLL_H
		int fd = ready[i].data.fd;
		if (ready[i].events & EPOLLIN)  events |= ROCKETS_POLL_IN;
		if (ready[i].events & EPOLLOUT) events |= ROCKETS_POLL_OUT;
		if (ready[i].events & (EPOLLHUP | EPOLLRDHUP | EPOLLERR)) events |= ROCKETS_POLL_HUP;
		ZVAL_LONG(&value, events);
		zend_hash_index_add_new(Z_ARRVAL_P(return_value), fd, &value);
#else
		zend_ulong fd = ready[i].ident;
		events = ready[i].filter == EVFILT_READ ? ROCKETS_POLL_IN : ROCKETS_POLL_OUT;
		if (ready[i].flags & EV_EOF) events |= ROCKETS_POLL_HUP;
		zval *known = zend_hash_index_find(Z_ARRVAL_P(return_value), fd);
		if (known) {
			Z_LVAL_P(known) |= events;
		} else {
			ZVAL_LONG(&value, events);
			zend_hash_index_add_new(Z_ARRVAL_P(return_value), fd, &value);
		}
#endif
	}
}
