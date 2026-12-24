/* SHA-512 of OpenSSL under the name the OpenSSH sources use (not upstream) */
#ifndef XNOTE_BCRYPT_CRYPTO_API_H
#define XNOTE_BCRYPT_CRYPTO_API_H

#include <openssl/sha.h>

#define crypto_hash_sha512_BYTES 64
#define crypto_hash_sha512(out, in, size) ((void)SHA512((const unsigned char*)(in), (size), (out)))

#endif
