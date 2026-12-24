# Static deps in the app: included by the root CMakeLists.txt BEFORE find_package(utils), since libutils finds
# OpenSSL itself (find_dependency) and the first search wins
#   -DXNOTE_STATIC_DEPS=ON   every static dependency from the prefix of scripts/deps.sh (release CI)
#   OFF (default)            the system packages (openssl-devel, zlib-devel, libarchive-devel, xz-devel, libharu-devel)
include_guard(GLOBAL)
option(XNOTE_STATIC_DEPS "Static dependencies of scripts/deps.sh instead of the system packages" OFF)
include(${CMAKE_CURRENT_LIST_DIR}/prefix.cmake)

# A cached result of the other mode is searched again (switch of XNOTE_STATIC_DEPS in the same build folder)
foreach(var OPENSSL_INCLUDE_DIR OPENSSL_CRYPTO_LIBRARY OPENSSL_SSL_LIBRARY)
    if(DEFINED CACHE{${var}})
        cmake_path(IS_PREFIX XNOTE_DEPS_PREFIX "${${var}}" NORMALIZE in_prefix)
        if((in_prefix AND NOT XNOTE_STATIC_DEPS) OR (NOT in_prefix AND XNOTE_STATIC_DEPS))
            unset(${var} CACHE)
        endif()
    endif()
endforeach()
unset(__pkg_config_checked__OPENSSL CACHE) # pkg-config result of FindOpenSSL (dependencies of the static libraries)

if(XNOTE_STATIC_DEPS)
    xnote_deps_check()
    set(OPENSSL_ROOT_DIR ${XNOTE_DEPS_PREFIX})
    set(OPENSSL_USE_STATIC_LIBS ON)
    set(ENV{PKG_CONFIG_PATH} "${XNOTE_DEPS_PREFIX}/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}") # its openssl.pc, not the system one (-lz)
    if(CMAKE_CROSSCOMPILING)
        list(PREPEND CMAKE_FIND_ROOT_PATH ${XNOTE_DEPS_PREFIX}) # the MinGW toolchain searches its roots only
    endif()
    message(STATUS "XNOTE_STATIC_DEPS: dependencies from ${XNOTE_DEPS_PREFIX}")
endif()
