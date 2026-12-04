cmake_minimum_required(VERSION 3.20)
set(TARGET xnote_deps)
if(NOT CMAKE_TOOLCHAIN_FILE AND NOT DEFINED CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER clang) # Same compiler as the app; the MinGW toolchain (cmake/toolchain/mingw-w64.cmake) wins
endif()
project(${TARGET} LANGUAGES C)

# Static deps superbuild: zlib then OpenSSL, static only, installed into XNOTE_DEPS_PREFIX
# Driven by scripts/deps.sh [linux|mingw|all], never by the app configure (network only here)

# =========================
# Options
# =========================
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
    set(OPENSSL_CONFIGURE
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
