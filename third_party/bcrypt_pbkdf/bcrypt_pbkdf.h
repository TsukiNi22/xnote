/* Declaration of bcrypt_pbkdf.c (not upstream) */
#ifndef XNOTE_BCRYPT_PBKDF_H
#define XNOTE_BCRYPT_PBKDF_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 0 on success, -1 on bad parameters (key then filled with random bytes) */
int bcrypt_pbkdf(const char* pass, size_t passlen, const uint8_t* salt, size_t saltlen, uint8_t* key, size_t keylen, unsigned int rounds);

#ifdef __cplusplus
}
#endif

#endif
