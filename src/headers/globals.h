#ifndef GLOBALS_H
#define GLOBALS_H

#include <stdint.h>
#include <stdio.h>
#include <sodium.h>

#define MAX_FILES 100
#define BMP_HEADER_SIZE 54
#define BITS_PER_PIXEL_BYTE 2
#define PIXEL_MASK 0xFC  // 11111100

// libsodium params
#define KDF_OPSLIMIT crypto_pwhash_OPSLIMIT_MODERATE
#define KDF_MEMLIMIT crypto_pwhash_MEMLIMIT_MODERATE

// Estruturas
struct fs_header {
    uint32_t magic;
    uint32_t total_size;
    uint32_t num_files;
    uint32_t pixel_data_offset;
    uint32_t pixel_data_size;
};

struct fs_file_entry {
    char name[256];
    uint32_t offset;           // offset em bits
    uint32_t size;             // tamanho original
    uint32_t compressed_size;
    uint32_t stored_size;      // tamanho criptografado
    unsigned char salt[crypto_pwhash_SALTBYTES];
    unsigned char nonce[crypto_secretbox_NONCEBYTES];
    int used;
    int is_encrypted;
};

// Variáveis globais
extern struct fs_file_entry files[MAX_FILES];
extern int num_files;
extern uint64_t next_free_bit_offset;
extern uint32_t total_size;
extern uint32_t pixel_data_offset;
extern uint32_t pixel_data_size;
extern FILE *bmp_file;
extern char *password;

#endif
