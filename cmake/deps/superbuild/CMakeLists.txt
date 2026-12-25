cmake_minimum_required(VERSION 3.20)
set(TARGET xnote_deps)
if(NOT CMAKE_TOOLCHAIN_FILE AND NOT DEFINED CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER clang) # Same compiler as the app; the MinGW toolchain (cmake/toolchain/mingw-w64.cmake) wins
endif()
project(${TARGET} LANGUAGES C)

# Static deps superbuild: zlib, OpenSSL, zstd, xz, libarchive, libharu, curl, lexbor, libevent and Tor, static only,
# installed into XNOTE_DEPS_PREFIX
# Driven by scripts/deps.sh [linux|mingw|all], never by the app configure (network only here)

# =========================
# Options
# =========================
option(XNOTE_DEPS_TOR "Build libevent and libtor (XNOTE_WITH_TOR)" ON)
set(XNOTE_DEPS_JOBS 2 CACHE STRING "Parallel jobs of each dependency build (low RAM machine: 2 at most)")
set(XNOTE_DEPS_DOWNLOAD_DIR "$ENV{HOME}/.cache/xnote-deps/downloads" CACHE PATH "Tarballs kept between builds")

# =========================
# Requirement
# =========================
include(ExternalProject)
include(${CMAKE_CURRENT_SOURCE_DIR}/versions.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/prefix.cmake)
find_program(PERL_PROGRAM perl REQUIRED) # OpenSSL Configure (modules IPC::Cmd, Time::Piece, FindBin)
find_program(MAKE_PROGRAM NAMES gmake make REQUIRED) # OpenSSL build

message(STATUS "xnote deps: ${XNOTE_DEPS_TRIPLET} -> ${XNOTE_DEPS_PREFIX}")

# =========================
# zlib
# =========================
set(ZLIB_CMAKE_ARGS
    -DCMAKE_INSTALL_PREFIX=${XNOTE_DEPS_PREFIX}
    -DCMAKE_INSTALL_LIBDIR=lib
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON # linked into the PIE executable
    -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
    -DZLIB_BUILD_SHARED=OFF
    -DZLIB_BUILD_STATIC=ON
    -DZLIB_BUILD_TESTING=OFF
)
if(CMAKE_TOOLCHAIN_FILE)
    list(APPEND ZLIB_CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE})
endif()

ExternalProject_Add(zlib
    URL ${XNOTE_ZLIB_URL}
    URL_HASH SHA256=${XNOTE_ZLIB_SHA256}
    DOWNLOAD_DIR ${XNOTE_DEPS_DOWNLOAD_DIR}
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    CMAKE_ARGS ${ZLIB_CMAKE_ARGS}
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --parallel ${XNOTE_DEPS_JOBS}
    INSTALL_COMMAND ${CMAKE_COMMAND} --install <BINARY_DIR>
)

# =========================
# OpenSSL
# =========================
# Static libraries only: no programs, docs, tests, legacy provider, loadable modules or automatic openssl.cnf
set(OPENSSL_OPTIONS
    no-shared
    no-apps
    no-docs
    no-tests
    no-legacy
    no-module
    no-dso
    no-autoload-config # a config file never changes the crypto of the app
    no-zlib
)
if(WIN32)
    set(OPENSSL_CONFIGURE # CC, AR, RC of the environment would get the cross prefix a second time
        ${CMAKE_COMMAND} -E env --unset=CC --unset=CXX --unset=AR --unset=RANLIB --unset=RC
        ${PERL_PROGRAM} <SOURCE_DIR>/Configure mingw64
        --cross-compile-prefix=${MINGW_PREFIX}-
    )
else()
    set(OPENSSL_CONFIGURE
        ${CMAKE_COMMAND} -E env CC=${CMAKE_C_COMPILER}
        ${PERL_PROGRAM} <SOURCE_DIR>/Configure linux-x86_64
        -fPIC # linked into the PIE executable
    )
endif()

ExternalProject_Add(openssl
    URL ${XNOTE_OPENSSL_URL}
    URL_HASH SHA256=${XNOTE_OPENSSL_SHA256}
    DOWNLOAD_DIR ${XNOTE_DEPS_DOWNLOAD_DIR}
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    BUILD_IN_SOURCE ON
    CONFIGURE_COMMAND
        ${OPENSSL_CONFIGURE}
        ${OPENSSL_OPTIONS}
        --prefix=${XNOTE_DEPS_PREFIX}
        --libdir=lib
    BUILD_COMMAND ${MAKE_PROGRAM} -j${XNOTE_DEPS_JOBS} build_libs
    INSTALL_COMMAND ${MAKE_PROGRAM} install_dev
    DEPENDS zlib # one dependency at a time (low RAM)
)

# =========================
# Common CMake options (every CMake dependency)
# =========================
if(WIN32)
    set(ZLIB_STATIC_NAME libzs.a) # zlib names its MinGW static library zs
else()
    set(ZLIB_STATIC_NAME libz.a)
endif()
set(COMMON_CMAKE_ARGS
    -DCMAKE_INSTALL_PREFIX=${XNOTE_DEPS_PREFIX}
    -DCMAKE_INSTALL_LIBDIR=lib
    -DCMAKE_PREFIX_PATH=${XNOTE_DEPS_PREFIX}
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON # linked into the PIE executable
    -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
    -DBUILD_SHARED_LIBS=OFF
    -DBUILD_TESTING=OFF
    -DZLIB_INCLUDE_DIR=${XNOTE_DEPS_PREFIX}/include # our zlib, never the one of the system (a dll on MinGW)
    -DZLIB_LIBRARY=${XNOTE_DEPS_PREFIX}/lib/${ZLIB_STATIC_NAME}
)
if(CMAKE_TOOLCHAIN_FILE)
    list(APPEND COMMON_CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DCMAKE_FIND_ROOT_PATH=${XNOTE_DEPS_PREFIX})
endif()

# One pinned CMake dependency: xnote_dep(<name> <KEY of versions.cmake> <dependency before it> [ExternalProject args])
function(xnote_dep name key after)
    ExternalProject_Add(${name}
        URL ${XNOTE_${key}_URL}
        URL_HASH SHA256=${XNOTE_${key}_SHA256}
        DOWNLOAD_DIR ${XNOTE_DEPS_DOWNLOAD_DIR}
        DOWNLOAD_EXTRACT_TIMESTAMP OFF
        BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --parallel ${XNOTE_DEPS_JOBS}
        INSTALL_COMMAND ${CMAKE_COMMAND} --install <BINARY_DIR>
        DEPENDS ${after} # one dependency at a time (low RAM)
        ${ARGN}
    )
endfunction()

# =========================
# zstd and xz
# =========================
xnote_dep(zstd ZSTD openssl
    SOURCE_SUBDIR build/cmake
    CMAKE_ARGS ${COMMON_CMAKE_ARGS}
        -DZSTD_BUILD_PROGRAMS=OFF
        -DZSTD_BUILD_SHARED=OFF
        -DZSTD_BUILD_STATIC=ON
        -DZSTD_BUILD_TESTS=OFF
)
xnote_dep(xz XZ zstd
    CMAKE_ARGS ${COMMON_CMAKE_ARGS}
        -DXZ_NLS=OFF
        -DXZ_DOC=OFF
        -DXZ_TOOL_XZ=OFF
        -DXZ_TOOL_XZDEC=OFF
        -DXZ_TOOL_LZMADEC=OFF
        -DXZ_TOOL_LZMAINFO=OFF
        -DXZ_TOOL_SCRIPTS=OFF
)

# =========================
# libarchive
# =========================
# Deflate, LZMA, zstd and AES-256 (OpenSSL, on Windows too) only: nothing else of the system is picked up
set(LIBARCHIVE_OPTIONS
    -DENABLE_OPENSSL=ON
    -DENABLE_ZLIB=ON
    -DENABLE_LZMA=ON
    -DENABLE_ZSTD=ON
    -DENABLE_CNG=OFF
    -DENABLE_ACL=OFF
    -DENABLE_XATTR=OFF
    -DENABLE_ICONV=OFF
    -DENABLE_BZip2=OFF
    -DENABLE_LZ4=OFF
    -DENABLE_LZO=OFF
    -DENABLE_LIBB2=OFF
    -DENABLE_LIBXML2=OFF
    -DENABLE_EXPAT=OFF
    -DENABLE_PCREPOSIX=OFF
    -DENABLE_PCRE2POSIX=OFF
    -DENABLE_NETTLE=OFF
    -DENABLE_MBEDTLS=OFF
    -DENABLE_TAR=OFF
    -DENABLE_CPIO=OFF
    -DENABLE_CAT=OFF
    -DENABLE_UNZIP=OFF
    -DENABLE_TEST=OFF
    -DOPENSSL_ROOT_DIR=${XNOTE_DEPS_PREFIX}
    -DOPENSSL_USE_STATIC_LIBS=ON
)
if(WIN32)
    list(APPEND LIBARCHIVE_OPTIONS "-DCMAKE_C_FLAGS=-DLZMA_API_STATIC") # liblzma.a, not its dll
    # The probe links libcrypto.a without the Windows libraries it needs and fails: without PBKDF2 no AES zip
    list(APPEND LIBARCHIVE_OPTIONS -DHAVE_PKCS5_PBKDF2_HMAC_SHA1=1)
endif()
xnote_dep(libarchive LIBARCHIVE xz
    CMAKE_ARGS ${COMMON_CMAKE_ARGS} ${LIBARCHIVE_OPTIONS}
)

# =========================
# libharu
# =========================
xnote_dep(libharu LIBHARU libarchive
    CMAKE_ARGS ${COMMON_CMAKE_ARGS}
        -DLIBHPDF_EXAMPLES=OFF
        -DCMAKE_DISABLE_FIND_PACKAGE_PNG=ON # no picture in the PDF export
)

# =========================
# curl and lexbor
# =========================
# HTTP and HTTPS with the SOCKS and HTTP proxies, nothing else of the system is picked up
set(CURL_OPTIONS
    -DBUILD_CURL_EXE=OFF
    -DCURL_USE_LIBPSL=OFF
    -DCURL_USE_LIBSSH2=OFF
    -DUSE_NGHTTP2=OFF
    -DUSE_LIBIDN2=OFF
    -DCURL_BROTLI=OFF
    -DCURL_ZSTD=OFF
    -DCURL_ZLIB=ON
    -DOPENSSL_ROOT_DIR=${XNOTE_DEPS_PREFIX}
    -DOPENSSL_USE_STATIC_LIBS=ON
)
foreach(protocol DICT FILE FTP GOPHER IMAP IPFS LDAP LDAPS MQTT POP3 RTSP SMTP TELNET TFTP WEBSOCKETS)
    list(APPEND CURL_OPTIONS -DCURL_DISABLE_${protocol}=ON) # curl has no HTTP_ONLY switch any more
endforeach()
if(WIN32)
    list(APPEND CURL_OPTIONS -DCURL_USE_SCHANNEL=ON -DCURL_USE_OPENSSL=OFF) # the certificates of the system
else()
    list(APPEND CURL_OPTIONS -DCURL_USE_OPENSSL=ON)
endif()
xnote_dep(curl CURL libharu
    CMAKE_ARGS ${COMMON_CMAKE_ARGS} ${CURL_OPTIONS}
)
xnote_dep(lexbor LEXBOR curl
    CMAKE_ARGS ${COMMON_CMAKE_ARGS}
        -DLEXBOR_BUILD_SHARED=OFF
        -DLEXBOR_BUILD_STATIC=ON
)

# =========================
# libevent and Tor
# =========================
# The Tor client only (no relay, no directory authority): libtor.a and its public header
if(XNOTE_DEPS_TOR)
    xnote_dep(libevent LIBEVENT lexbor
        PATCH_COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=<SOURCE_DIR> -P ${CMAKE_CURRENT_SOURCE_DIR}/patch-libevent.cmake
        CMAKE_ARGS ${COMMON_CMAKE_ARGS}
            -DCMAKE_POLICY_VERSION_MINIMUM=3.5
            -DEVENT__LIBRARY_TYPE=STATIC
            -DEVENT__DISABLE_OPENSSL=ON
            -DEVENT__DISABLE_BENCHMARK=ON
            -DEVENT__DISABLE_REGRESS=ON
            -DEVENT__DISABLE_SAMPLES=ON
            -DEVENT__DISABLE_TESTS=ON
    )
    set(TOR_HOST "")
    if(CMAKE_TOOLCHAIN_FILE)
        set(TOR_HOST --host=${MINGW_PREFIX})
    endif()
    ExternalProject_Add(tor
        URL ${XNOTE_TOR_URL}
        URL_HASH SHA256=${XNOTE_TOR_SHA256}
        DOWNLOAD_DIR ${XNOTE_DEPS_DOWNLOAD_DIR}
        DOWNLOAD_EXTRACT_TIMESTAMP ON # autotools: the dates of the archive keep its generated files up to date
        CONFIGURE_COMMAND <SOURCE_DIR>/configure ${TOR_HOST}
            --prefix=${XNOTE_DEPS_PREFIX}
            --enable-static-openssl --with-openssl-dir=${XNOTE_DEPS_PREFIX}
            --enable-static-libevent --with-libevent-dir=${XNOTE_DEPS_PREFIX}
            --enable-static-zlib --with-zlib-dir=${XNOTE_DEPS_PREFIX}
            --disable-module-relay --disable-module-dirauth --disable-unittests --disable-tool-name-check
            --disable-seccomp --disable-libscrypt ac_cv_lib_cap_cap_init=no
            --disable-asciidoc --disable-manpage --disable-html-manual --disable-systemd --disable-lzma --disable-zstd
        BUILD_COMMAND ${MAKE_PROGRAM} -j${XNOTE_DEPS_JOBS} libtor.a
        INSTALL_COMMAND ${CMAKE_COMMAND} -E copy <BINARY_DIR>/libtor.a ${XNOTE_DEPS_PREFIX}/lib/libtor.a
        COMMAND ${CMAKE_COMMAND} -E copy <SOURCE_DIR>/src/feature/api/tor_api.h ${XNOTE_DEPS_PREFIX}/include/tor_api.h
        DEPENDS libevent # one dependency at a time (low RAM)
    )
endif()
