/* What the OpenSSH sources next to this file expect from their portability layer (not upstream) */
#ifndef XNOTE_BCRYPT_INCLUDES_H
#define XNOTE_BCRYPT_INCLUDES_H

#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <sys/types.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define HAVE_STDLIB_H 1
#define HAVE_BLF_H 1
#define explicit_bzero(data, size) OPENSSL_cleanse((data), (size))
#define freezero(data, size) OPENSSL_clear_free_libc((data), (size))
#define arc4random_buf(data, size) ((void)RAND_bytes((unsigned char*)(data), (int)(size)))

static inline void OPENSSL_clear_free_libc(void* data, size_t size)
{
    OPENSSL_cleanse(data, size);
    free(data);
}

#ifdef _WIN32
typedef uint8_t u_int8_t;
typedef uint16_t u_int16_t;
typedef uint32_t u_int32_t;
#endif

#endif
