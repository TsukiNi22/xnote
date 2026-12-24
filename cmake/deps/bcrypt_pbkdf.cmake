# bcrypt_pbkdf of OpenSSH portable V_10_6_P2 (third_party/bcrypt_pbkdf, ISC and BSD-3-Clause): OpenSSH private keys
add_library(xnote_bcrypt_pbkdf STATIC
    ${CMAKE_SOURCE_DIR}/third_party/bcrypt_pbkdf/bcrypt_pbkdf.c
    ${CMAKE_SOURCE_DIR}/third_party/bcrypt_pbkdf/blowfish.c
)
add_library(xnote::bcrypt_pbkdf ALIAS xnote_bcrypt_pbkdf)
target_include_directories(xnote_bcrypt_pbkdf SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/bcrypt_pbkdf)
target_link_libraries(xnote_bcrypt_pbkdf PRIVATE OpenSSL::Crypto)
target_compile_options(xnote_bcrypt_pbkdf PRIVATE
    -w # third-party code: no warning
    -g0
    -O2
)
