PHP_ARG_ENABLE([rockets],
  [whether to enable rockets support],
  [AS_HELP_STRING([--enable-rockets], [Enable rockets support])])

PHP_ARG_ENABLE([rockets-ssl],
  [whether to enable TLS in rockets],
  [AS_HELP_STRING([--disable-rockets-ssl], [Disable TLS in rockets, OpenSSL is not needed then])],
  [yes],
  [no])

if test "$PHP_ROCKETS" != "no"; then
  AC_CHECK_FUNCS([accept4])
  AC_CHECK_HEADERS([sys/epoll.h sys/event.h])

  ROCKETS_SOURCES="rockets.c poll.c"
  if test "$PHP_ROCKETS_SSL" != "no"; then
    PKG_CHECK_MODULES([ROCKETS_SSL], [openssl >= 3.0])
    PHP_EVAL_INCLINE([$ROCKETS_SSL_CFLAGS])
    PHP_EVAL_LIBLINE([$ROCKETS_SSL_LIBS], [ROCKETS_SHARED_LIBADD])
    AC_DEFINE([HAVE_ROCKETS_SSL], [1], [Define to 1 if rockets has TLS.])
    ROCKETS_SOURCES="$ROCKETS_SOURCES ssl.c"
  fi

  PHP_NEW_EXTENSION([rockets], [$ROCKETS_SOURCES], [$ext_shared])
  PHP_SUBST([ROCKETS_SHARED_LIBADD])
fi
