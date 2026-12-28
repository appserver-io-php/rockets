/* This is a generated file, edit rockets.stub.php instead.
 * Stub hash: 0944f6e57695ffb20a5f3289885088e7498b2946 */

#include "zend_constants.h"

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_test, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

#define arginfo_rockets_errno arginfo_rockets_test

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_socket, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, domain, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, type, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, protocol, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_bind, 0, 3, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO(0, port, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, family, IS_LONG, 0, "2")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_listen, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, backlog, IS_LONG, 0, "128")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_accept, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, blocking, _IS_BOOL, 0, "true")
ZEND_END_ARG_INFO()

#define arginfo_rockets_connect arginfo_rockets_bind

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_rockets_getsockname, 0, 1, MAY_BE_ARRAY|MAY_BE_LONG)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
ZEND_END_ARG_INFO()

#define arginfo_rockets_getpeername arginfo_rockets_getsockname

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_close, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_shutdown, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, how, IS_LONG, 0, "2")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_set_blocking, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, blocking, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_setsockopt, 0, 4, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, level, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, option, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, value, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_getsockopt, 0, 3, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, level, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, option, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_rockets_recv, 0, 1, MAY_BE_STRING|MAY_BE_LONG)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, length, IS_LONG, 0, "128")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, flags, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_send, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, data, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, flags, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_sendv, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, parts, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, flags, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_sendfile, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, path, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, offset, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, length, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

#define arginfo_rockets_poll_create arginfo_rockets_test

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_poll_set, 0, 3, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, poll, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, events, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_rockets_poll_wait, 0, 1, MAY_BE_ARRAY|MAY_BE_LONG)
	ZEND_ARG_TYPE_INFO(0, poll, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, timeout, IS_LONG, 0, "-1")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, max, IS_LONG, 0, "256")
ZEND_END_ARG_INFO()

#if defined(HAVE_ROCKETS_SSL)
ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_new, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_free, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_set_options, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, options, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_set_min_proto_version, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, version, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_set_groups, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, groups, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_use_certificate_file, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, path, IS_STRING, 0)
ZEND_END_ARG_INFO()

#define arginfo_rockets_SSL_CTX_use_PrivateKey_file arginfo_rockets_SSL_CTX_use_certificate_file

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_set_alpn_protos, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, protocols, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_add_host, 0, 3, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, name, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO(0, host_ctx, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_load_verify_locations, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, path, IS_STRING, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_CTX_set_verify, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ctx, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, mode, IS_LONG, 0)
ZEND_END_ARG_INFO()

#define arginfo_rockets_SSL_new arginfo_rockets_SSL_CTX_free

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_free, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_set_fd, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, fd, IS_LONG, 0)
ZEND_END_ARG_INFO()

#define arginfo_rockets_SSL_accept arginfo_rockets_SSL_free

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_connect, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, host, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_rockets_SSL_read, 0, 1, MAY_BE_STRING|MAY_BE_LONG)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, length, IS_LONG, 0, "16384")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_write, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, data, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_sendfile, 0, 2, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, path, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, offset, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, length, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_has_pending, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
ZEND_END_ARG_INFO()

#define arginfo_rockets_SSL_shutdown arginfo_rockets_SSL_free

#define arginfo_rockets_SSL_get_error arginfo_rockets_SSL_free

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_error, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_rockets_SSL_get_info, 0, 1, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO(0, ssl, IS_LONG, 0)
ZEND_END_ARG_INFO()
#endif

ZEND_FUNCTION(rockets_test);
ZEND_FUNCTION(rockets_errno);
ZEND_FUNCTION(rockets_socket);
ZEND_FUNCTION(rockets_bind);
ZEND_FUNCTION(rockets_listen);
ZEND_FUNCTION(rockets_accept);
ZEND_FUNCTION(rockets_connect);
ZEND_FUNCTION(rockets_getsockname);
ZEND_FUNCTION(rockets_getpeername);
ZEND_FUNCTION(rockets_close);
ZEND_FUNCTION(rockets_shutdown);
ZEND_FUNCTION(rockets_set_blocking);
ZEND_FUNCTION(rockets_setsockopt);
ZEND_FUNCTION(rockets_getsockopt);
ZEND_FUNCTION(rockets_recv);
ZEND_FUNCTION(rockets_send);
ZEND_FUNCTION(rockets_sendv);
ZEND_FUNCTION(rockets_sendfile);
ZEND_FUNCTION(rockets_poll_create);
ZEND_FUNCTION(rockets_poll_set);
ZEND_FUNCTION(rockets_poll_wait);
#if defined(HAVE_ROCKETS_SSL)
ZEND_FUNCTION(rockets_SSL_CTX_new);
ZEND_FUNCTION(rockets_SSL_CTX_free);
ZEND_FUNCTION(rockets_SSL_CTX_set_options);
ZEND_FUNCTION(rockets_SSL_CTX_set_min_proto_version);
ZEND_FUNCTION(rockets_SSL_CTX_set_groups);
ZEND_FUNCTION(rockets_SSL_CTX_use_certificate_file);
ZEND_FUNCTION(rockets_SSL_CTX_use_PrivateKey_file);
ZEND_FUNCTION(rockets_SSL_CTX_set_alpn_protos);
ZEND_FUNCTION(rockets_SSL_CTX_add_host);
ZEND_FUNCTION(rockets_SSL_CTX_load_verify_locations);
ZEND_FUNCTION(rockets_SSL_CTX_set_verify);
ZEND_FUNCTION(rockets_SSL_new);
ZEND_FUNCTION(rockets_SSL_free);
ZEND_FUNCTION(rockets_SSL_set_fd);
ZEND_FUNCTION(rockets_SSL_accept);
ZEND_FUNCTION(rockets_SSL_connect);
ZEND_FUNCTION(rockets_SSL_read);
ZEND_FUNCTION(rockets_SSL_write);
ZEND_FUNCTION(rockets_SSL_sendfile);
ZEND_FUNCTION(rockets_SSL_has_pending);
ZEND_FUNCTION(rockets_SSL_shutdown);
ZEND_FUNCTION(rockets_SSL_get_error);
ZEND_FUNCTION(rockets_SSL_error);
ZEND_FUNCTION(rockets_SSL_get_info);
#endif

static const zend_function_entry ext_functions[] = {
	ZEND_FE(rockets_test, arginfo_rockets_test)
	ZEND_FE(rockets_errno, arginfo_rockets_errno)
	ZEND_FE(rockets_socket, arginfo_rockets_socket)
	ZEND_FE(rockets_bind, arginfo_rockets_bind)
	ZEND_FE(rockets_listen, arginfo_rockets_listen)
	ZEND_FE(rockets_accept, arginfo_rockets_accept)
	ZEND_FE(rockets_connect, arginfo_rockets_connect)
	ZEND_FE(rockets_getsockname, arginfo_rockets_getsockname)
	ZEND_FE(rockets_getpeername, arginfo_rockets_getpeername)
	ZEND_FE(rockets_close, arginfo_rockets_close)
	ZEND_FE(rockets_shutdown, arginfo_rockets_shutdown)
	ZEND_FE(rockets_set_blocking, arginfo_rockets_set_blocking)
	ZEND_FE(rockets_setsockopt, arginfo_rockets_setsockopt)
	ZEND_FE(rockets_getsockopt, arginfo_rockets_getsockopt)
	ZEND_FE(rockets_recv, arginfo_rockets_recv)
	ZEND_FE(rockets_send, arginfo_rockets_send)
	ZEND_FE(rockets_sendv, arginfo_rockets_sendv)
	ZEND_FE(rockets_sendfile, arginfo_rockets_sendfile)
	ZEND_FE(rockets_poll_create, arginfo_rockets_poll_create)
	ZEND_FE(rockets_poll_set, arginfo_rockets_poll_set)
	ZEND_FE(rockets_poll_wait, arginfo_rockets_poll_wait)
#if defined(HAVE_ROCKETS_SSL)
	ZEND_FE(rockets_SSL_CTX_new, arginfo_rockets_SSL_CTX_new)
	ZEND_FE(rockets_SSL_CTX_free, arginfo_rockets_SSL_CTX_free)
	ZEND_FE(rockets_SSL_CTX_set_options, arginfo_rockets_SSL_CTX_set_options)
	ZEND_FE(rockets_SSL_CTX_set_min_proto_version, arginfo_rockets_SSL_CTX_set_min_proto_version)
	ZEND_FE(rockets_SSL_CTX_set_groups, arginfo_rockets_SSL_CTX_set_groups)
	ZEND_FE(rockets_SSL_CTX_use_certificate_file, arginfo_rockets_SSL_CTX_use_certificate_file)
	ZEND_FE(rockets_SSL_CTX_use_PrivateKey_file, arginfo_rockets_SSL_CTX_use_PrivateKey_file)
	ZEND_FE(rockets_SSL_CTX_set_alpn_protos, arginfo_rockets_SSL_CTX_set_alpn_protos)
	ZEND_FE(rockets_SSL_CTX_add_host, arginfo_rockets_SSL_CTX_add_host)
	ZEND_FE(rockets_SSL_CTX_load_verify_locations, arginfo_rockets_SSL_CTX_load_verify_locations)
	ZEND_FE(rockets_SSL_CTX_set_verify, arginfo_rockets_SSL_CTX_set_verify)
	ZEND_FE(rockets_SSL_new, arginfo_rockets_SSL_new)
	ZEND_FE(rockets_SSL_free, arginfo_rockets_SSL_free)
	ZEND_FE(rockets_SSL_set_fd, arginfo_rockets_SSL_set_fd)
	ZEND_FE(rockets_SSL_accept, arginfo_rockets_SSL_accept)
	ZEND_FE(rockets_SSL_connect, arginfo_rockets_SSL_connect)
	ZEND_FE(rockets_SSL_read, arginfo_rockets_SSL_read)
	ZEND_FE(rockets_SSL_write, arginfo_rockets_SSL_write)
	ZEND_FE(rockets_SSL_sendfile, arginfo_rockets_SSL_sendfile)
	ZEND_FE(rockets_SSL_has_pending, arginfo_rockets_SSL_has_pending)
	ZEND_FE(rockets_SSL_shutdown, arginfo_rockets_SSL_shutdown)
	ZEND_FE(rockets_SSL_get_error, arginfo_rockets_SSL_get_error)
	ZEND_FE(rockets_SSL_error, arginfo_rockets_SSL_error)
	ZEND_FE(rockets_SSL_get_info, arginfo_rockets_SSL_get_info)
#endif
	ZEND_FE_END
};

static void register_rockets_symbols(int module_number)
{
	REGISTER_LONG_CONSTANT("ROCKETS_POLL_IN", ROCKETS_POLL_IN, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_POLL_OUT", ROCKETS_POLL_OUT, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_POLL_HUP", ROCKETS_POLL_HUP, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_POLL_ONESHOT", ROCKETS_POLL_ONESHOT, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_POLL_EDGE", ROCKETS_POLL_EDGE, CONST_PERSISTENT);
#if defined(HAVE_ROCKETS_SSL)
	REGISTER_LONG_CONSTANT("ROCKETS_TLS1_2", TLS1_2_VERSION, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_TLS1_3", TLS1_3_VERSION, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_VERIFY_NONE", SSL_VERIFY_NONE, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_VERIFY_PEER", SSL_VERIFY_PEER, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_VERIFY_FAIL_IF_NO_PEER_CERT", SSL_VERIFY_FAIL_IF_NO_PEER_CERT, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_OP_NO_TICKET", SSL_OP_NO_TICKET, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_OP_ENABLE_KTLS", SSL_OP_ENABLE_KTLS, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_ERROR_NONE", SSL_ERROR_NONE, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_ERROR_SSL", SSL_ERROR_SSL, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_ERROR_WANT_READ", SSL_ERROR_WANT_READ, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_ERROR_WANT_WRITE", SSL_ERROR_WANT_WRITE, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_ERROR_SYSCALL", SSL_ERROR_SYSCALL, CONST_PERSISTENT);
	REGISTER_LONG_CONSTANT("ROCKETS_SSL_ERROR_ZERO_RETURN", SSL_ERROR_ZERO_RETURN, CONST_PERSISTENT);
#endif
}
