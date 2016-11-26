dnl Bitbux configuration probe.
dnl
dnl Run scripts/bootstrap.sh (or plain "autoconf") to turn this file into
dnl ./configure. The generated script writes config.mk, which the Makefile
dnl includes. There is no automake and no generated Makefile.

AC_PREREQ([2.59])
AC_INIT([bitbux], [0.1.0])
AC_CONFIG_SRCDIR([modules/app/src/app_bitbuxd_main.cpp])

AC_PROG_CXX
AC_LANG([C++])
AC_CHECK_TOOL([AR], [ar], [ar])

dnl The tree is written against the 1998 language standard.
AC_MSG_CHECKING([whether $CXX accepts -std=c++98])
bitbux_save_CXXFLAGS="$CXXFLAGS"
CXXFLAGS="$CXXFLAGS -std=c++98"
AC_COMPILE_IFELSE([AC_LANG_PROGRAM([[#include <vector>]], [[std::vector<int> v; v.push_back(1);]])],
    [AC_MSG_RESULT([yes])],
    [AC_MSG_RESULT([no])
     AC_MSG_ERROR([a C++ compiler that accepts -std=c++98 is required])])
CXXFLAGS="$bitbux_save_CXXFLAGS"

dnl 64-bit integers are spelled "long long" throughout.
AC_CHECK_SIZEOF([long long])
if test "$ac_cv_sizeof_long_long" != 8; then
    AC_MSG_ERROR([a 64-bit long long is required])
fi

dnl Optional install locations of the two libraries.
AC_ARG_WITH([openssl],
    [AS_HELP_STRING([--with-openssl=DIR], [OpenSSL installation prefix])],
    [CPPFLAGS="$CPPFLAGS -I$withval/include"
     LDFLAGS="$LDFLAGS -L$withval/lib"])

AC_ARG_WITH([bdb],
    [AS_HELP_STRING([--with-bdb=DIR], [Berkeley DB installation prefix])],
    [CPPFLAGS="$CPPFLAGS -I$withval/include"
     LDFLAGS="$LDFLAGS -L$withval/lib"])

dnl POSIX threads.
THREAD_LIBS=""
bitbux_save_LIBS="$LIBS"
LIBS=""
AC_SEARCH_LIBS([pthread_create], [pthread], [],
    [AC_MSG_ERROR([POSIX threads are required])])
THREAD_LIBS="$LIBS"
LIBS="$bitbux_save_LIBS"

dnl Sockets and name resolution live in separate libraries on some systems.
AC_SEARCH_LIBS([socket], [socket])
AC_SEARCH_LIBS([gethostbyname], [nsl])

AC_CHECK_HEADERS([sys/select.h sys/socket.h netinet/in.h arpa/inet.h netdb.h], [],
    [AC_MSG_ERROR([BSD socket headers are required])])

dnl OpenSSL: hashing, big numbers, elliptic curves, random numbers.
AC_CHECK_HEADERS([openssl/sha.h openssl/ripemd.h openssl/bn.h openssl/ec.h openssl/ecdsa.h openssl/rand.h openssl/evp.h], [],
    [AC_MSG_ERROR([OpenSSL development headers are required])])

SSL_LIBS="-lcrypto"
bitbux_save_LIBS="$LIBS"
LIBS="$SSL_LIBS $LIBS"
AC_MSG_CHECKING([for the secp256k1 curve in libcrypto])
AC_LINK_IFELSE([AC_LANG_PROGRAM(
    [[#include <openssl/ec.h>
      #include <openssl/obj_mac.h>]],
    [[EC_KEY* key = EC_KEY_new_by_curve_name(NID_secp256k1);
      EC_KEY_free(key);]])],
    [AC_MSG_RESULT([yes])],
    [AC_MSG_RESULT([no])
     AC_MSG_ERROR([libcrypto with elliptic curve support (secp256k1) is required])])
LIBS="$bitbux_save_LIBS"

dnl Berkeley DB with the C++ interface. The library name carries a version
dnl suffix on several systems, so a list of names is tried.
AC_CHECK_HEADER([db_cxx.h], [],
    [AC_MSG_ERROR([Berkeley DB C++ header db_cxx.h is required (try --with-bdb=DIR)])])

BDB_LIBS=""
AC_MSG_CHECKING([for the Berkeley DB C++ library])
for bitbux_lib in db_cxx db_cxx-5.3 db_cxx-5.1 db_cxx-5 db5_cxx db_cxx-4.8 db_cxx-4.7 db_cxx-4.6 db4_cxx db_cxx-6.2 db_cxx-6; do
    bitbux_save_LIBS="$LIBS"
    LIBS="-l$bitbux_lib $THREAD_LIBS $LIBS"
    AC_LINK_IFELSE([AC_LANG_PROGRAM(
        [[#include <db_cxx.h>]],
        [[DbEnv env(0); env.close(0);]])],
        [BDB_LIBS="-l$bitbux_lib"])
    LIBS="$bitbux_save_LIBS"
    if test -n "$BDB_LIBS"; then
        break
    fi
done
if test -z "$BDB_LIBS"; then
    AC_MSG_RESULT([not found])
    AC_MSG_ERROR([Berkeley DB C++ library is required (try --with-bdb=DIR)])
fi
AC_MSG_RESULT([$BDB_LIBS])

dnl Transactions with Db::exists need release 4.6 or later.
AC_MSG_CHECKING([whether Berkeley DB is at least 4.6])
AC_COMPILE_IFELSE([AC_LANG_PROGRAM(
    [[#include <db_cxx.h>]],
    [[#if DB_VERSION_MAJOR < 4 || (DB_VERSION_MAJOR == 4 && DB_VERSION_MINOR < 6)
      #error too old
      #endif]])],
    [AC_MSG_RESULT([yes])],
    [AC_MSG_RESULT([no])
     AC_MSG_ERROR([Berkeley DB 4.6 or later is required])])

AC_SUBST([THREAD_LIBS])
AC_SUBST([SSL_LIBS])
AC_SUBST([BDB_LIBS])

AC_CONFIG_FILES([config.mk])
AC_OUTPUT

AC_MSG_NOTICE([configured bitbux $PACKAGE_VERSION])
AC_MSG_NOTICE([  compiler:    $CXX $CXXFLAGS])
AC_MSG_NOTICE([  Berkeley DB: $BDB_LIBS])
AC_MSG_NOTICE([  OpenSSL:     $SSL_LIBS])
AC_MSG_NOTICE([now run "make" and "make check"])
# optimize coin selection loop
# harden ECDSA nonce handling
# clean up fee estimation sample under load
# relax lock ordering in net
# trim version message parse on 32-bit builds
# tighten ECDSA nonce handling
