# OpenSSL 3.2+ (system packages: openssl-devel, mingw64-openssl): AES-256-GCM, Argon2id (EVP_KDF), HKDF, random
# Task 2.F replaces the system library by the static one of the deps superbuild
find_package(OpenSSL 3.2 REQUIRED)
add_library(xnote_openssl INTERFACE)
add_library(xnote::openssl ALIAS xnote_openssl)
target_link_libraries(xnote_openssl INTERFACE OpenSSL::Crypto)
