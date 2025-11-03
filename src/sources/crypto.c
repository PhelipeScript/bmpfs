#include "../headers/crypto.h"
#include "../headers/globals.h"
#include <sodium.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

int derive_key_from_password(const char *pwd, const unsigned char *salt, unsigned char *key_out) {
    if (crypto_pwhash(key_out, crypto_secretbox_KEYBYTES,
                      pwd, strlen(pwd), salt,
                      KDF_OPSLIMIT, KDF_MEMLIMIT,
                      crypto_pwhash_ALG_ARGON2ID13) != 0) {
        return -1;
    }
    return 0;
}

int encrypt_with_password(const char *pwd, const unsigned char *plaintext, size_t plain_len,
                          unsigned char **cipher_out, size_t *cipher_len_out,
                          unsigned char *salt_out, unsigned char *nonce_out) {
    randombytes_buf(salt_out, crypto_pwhash_SALTBYTES);
    randombytes_buf(nonce_out, crypto_secretbox_NONCEBYTES);
    
    unsigned char key[crypto_secretbox_KEYBYTES];
    if (derive_key_from_password(pwd, salt_out, key) != 0) return -1;
    
    size_t c_len = plain_len + crypto_secretbox_MACBYTES;
    *cipher_out = malloc(c_len);
    if (!*cipher_out) { 
        sodium_memzero(key, sizeof key); 
        return -ENOMEM; 
    }
    
    if (crypto_secretbox_easy(*cipher_out, plaintext, plain_len, nonce_out, key) != 0) {
        free(*cipher_out);
        sodium_memzero(key, sizeof key);
        return -1;
    }
    
    *cipher_len_out = c_len;
    sodium_memzero(key, sizeof key);
    return 0;
}

int decrypt_with_password(const char *pwd, const unsigned char *cipher, size_t cipher_len,
                          const unsigned char *salt, const unsigned char *nonce,
                          unsigned char **plain_out, size_t plain_len_expected) {
    unsigned char key[crypto_secretbox_KEYBYTES];
    if (derive_key_from_password(pwd, salt, key) != 0) return -1;
    
    if (cipher_len < crypto_secretbox_MACBYTES) { 
        sodium_memzero(key, sizeof key); 
        return -1; 
    }
    
    *plain_out = malloc(plain_len_expected);
    if (!*plain_out) { 
        sodium_memzero(key, sizeof key); 
        return -ENOMEM; 
    }
    
    if (crypto_secretbox_open_easy(*plain_out, cipher, cipher_len, nonce, key) != 0) {
        free(*plain_out);
        sodium_memzero(key, sizeof key);
        return -1;
    }
    
    sodium_memzero(key, sizeof key);
    return 0;
}
