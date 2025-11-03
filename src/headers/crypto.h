// crypto.h
#ifndef CRYPTO_H
#define CRYPTO_H

#include <stddef.h>

int derive_key_from_password(const char *pwd, const unsigned char *salt, unsigned char *key_out);
int encrypt_with_password(const char *pwd, const unsigned char *plaintext, size_t plain_len,
                          unsigned char **cipher_out, size_t *cipher_len_out,
                          unsigned char *salt_out, unsigned char *nonce_out);
int decrypt_with_password(const char *pwd, const unsigned char *cipher, size_t cipher_len,
                          const unsigned char *salt, const unsigned char *nonce,
                          unsigned char **plain_out, size_t plain_len_expected);

#endif

