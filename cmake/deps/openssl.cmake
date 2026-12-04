# OpenSSL 3.2+: AES-256-GCM, Argon2id (EVP_KDF), HKDF, random
# XNOTE_STATIC_DEPS=ON: static OpenSSL 3.5 LTS of scripts/deps.sh (cmake/deps/superbuild/use.cmake, included before
# find_package(utils)); OFF: the system packages (openssl-devel, mingw64-openssl)
include(${CMAKE_SOURCE_DIR}/cmake/deps/superbuild/use.cmake) # once (include_guard): the root includes it first
find_package(OpenSSL 3.2 REQUIRED)
if(XNOTE_STATIC_DEPS)
    get_target_property(OPENSSL_CRYPTO_LOCATION OpenSSL::Crypto IMPORTED_LOCATION) # the target libutils links
    cmake_path(IS_PREFIX XNOTE_DEPS_PREFIX "${OPENSSL_CRYPTO_LOCATION}" NORMALIZE OPENSSL_IN_PREFIX)
    if(NOT OPENSSL_IN_PREFIX)
        message(FATAL_ERROR "XNOTE_STATIC_DEPS: OpenSSL found in ${OPENSSL_CRYPTO_LOCATION}, not in ${XNOTE_DEPS_PREFIX}: include cmake/deps/superbuild/use.cmake before find_package(utils)")
    endif()
    if(WIN32)
        set_property(TARGET OpenSSL::Crypto APPEND PROPERTY INTERFACE_LINK_LIBRARIES bcrypt) # BCryptGenRandom of the static libcrypto
    endif()
endif()
add_library(xnote_openssl INTERFACE)
add_library(xnote::openssl ALIAS xnote_openssl)
target_link_libraries(xnote_openssl INTERFACE OpenSSL::Crypto)
