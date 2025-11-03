#define FUSE_USE_VERSION 31
#include "headers/globals.h"
#include "headers/bmp_utils.h"
#include "headers/stego.h"
#include "headers/compress.h"
#include "headers/crypto.h"
#include "headers/fs.h"

#include <fuse3/fuse.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
#include <zlib.h>
#include <sodium.h>
#include <stddef.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

// Declaração das variáveis globais
struct fs_file_entry files[MAX_FILES];
int num_files = 0;
uint64_t next_free_bit_offset = 0;
uint32_t total_size = 0;
uint32_t pixel_data_offset = 0;
uint32_t pixel_data_size = 0;
FILE *bmp_file = NULL;
char *password = NULL;

static int bmpfs_getattr(const char *path, struct stat *stbuf, struct fuse_file_info *fi) {
    (void) fi;
    memset(stbuf, 0, sizeof(struct stat));
    
    if (strcmp(path, "/") == 0) {
        stbuf->st_mode = S_IFDIR | 0755;
        stbuf->st_nlink = 2;
        return 0;
    }
    
    struct fs_file_entry *f = find_file(path);
    if (f) {
        stbuf->st_mode = S_IFREG | 0644;
        stbuf->st_nlink = 1;
        stbuf->st_size = f->size;
        return 0;
    }
    
    return -ENOENT;
}

static int bmpfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                         off_t offset, struct fuse_file_info *fi,
                         enum fuse_readdir_flags flags) {
    (void) offset; (void) fi; (void) flags;
    
    if (strcmp(path, "/") != 0)
        return -ENOENT;
    
    filler(buf, ".", NULL, 0, 0);
    filler(buf, "..", NULL, 0, 0);
    
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used)
            filler(buf, files[i].name, NULL, 0, 0);
    }
    
    return 0;
}

static int bmpfs_create(const char *path, mode_t mode, struct fuse_file_info *fi) {
    (void) mode; (void) fi;
    
    if (find_file(path))
        return -EEXIST;
    
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            files[i].used = 1;
            const char *fname = path;
            if (fname[0] == '/') fname++;
            strncpy(files[i].name, fname, sizeof(files[i].name)-1);
            files[i].offset = 0;
            files[i].size = 0;
            files[i].stored_size = 0;
            files[i].compressed_size = 0;
            memset(files[i].salt, 0, sizeof files[i].salt);
            memset(files[i].nonce, 0, sizeof files[i].nonce);
            files[i].is_encrypted = 0;
            num_files++;
            persist_fs();
            return 0;
        }
    }
    
    return -ENOSPC;
}

static int bmpfs_unlink(const char *path) {
    struct fs_file_entry *f = find_file(path);
    if (!f) return -ENOENT;
    
    f->used = 0;
    num_files--;
    persist_fs();
    return 0;
}

static int bmpfs_open(const char *path, struct fuse_file_info *fi) {
    struct fs_file_entry *f = find_file(path);
    if (!f) return -ENOENT;
    return 0;
}

static int bmpfs_read(const char *path, char *buf, size_t size, off_t offset,
                      struct fuse_file_info *fi) {
    (void) fi;
    
    struct fs_file_entry *f = find_file(path);
    if (!f) return -ENOENT;
    if (f->size == 0) return 0;
    if (f->stored_size == 0) return 0;
    
    // Lê ciphertext da esteganografia
    unsigned char *cipher = malloc(f->stored_size);
    if (!cipher) return -ENOMEM;
    
    if (stego_read(f->offset, cipher, f->stored_size) != 0) {
        free(cipher);
        return -EIO;
    }
    
    // Decrypt
    size_t compressed_len = f->stored_size - crypto_secretbox_MACBYTES;
    unsigned char *compressed_buf = NULL;
    
    if (decrypt_with_password(password, cipher, f->stored_size, 
                              f->salt, f->nonce, &compressed_buf, compressed_len) != 0) {
        free(cipher);
        return -EACCES;
    }
    free(cipher);
    
    // Decompress
    unsigned char *outbuf = NULL;
    if (decompress_data(compressed_buf, compressed_len, &outbuf, f->size) < 0) {
        free(compressed_buf);
        return -EIO;
    }
    free(compressed_buf);
    
    // Copy requested portion
    if (offset >= f->size) {
        free(outbuf);
        return 0;
    }
    if (offset + size > f->size) 
        size = f->size - offset;
    
    memcpy(buf, outbuf + offset, size);
    free(outbuf);
    
    return size;
}

static int bmpfs_write(const char *path, const char *buf, size_t size,
                       off_t offset, struct fuse_file_info *fi) {
    (void) fi;
    
    struct fs_file_entry *f = find_file(path);
    if (!f) return -ENOENT;
    
    // Lê conteúdo existente se houver
    unsigned char *existing = NULL;
    size_t existing_size = f->size;
    
    if (f->size > 0 && f->stored_size > 0) {
        unsigned char *cipher = malloc(f->stored_size);
        if (!cipher) return -ENOMEM;
        
        if (stego_read(f->offset, cipher, f->stored_size) != 0) {
            free(cipher);
            return -EIO;
        }
        
        size_t compressed_len = f->stored_size - crypto_secretbox_MACBYTES;
        unsigned char *compressed_buf = NULL;
        
        if (decrypt_with_password(password, cipher, f->stored_size,
                                  f->salt, f->nonce, &compressed_buf, compressed_len) != 0) {
            free(cipher);
            return -EACCES;
        }
        free(cipher);
        
        if (decompress_data(compressed_buf, compressed_len, &existing, f->size) < 0) {
            free(compressed_buf);
            return -EIO;
        }
        free(compressed_buf);
    }
    
    // Prepara novo conteúdo
    size_t new_size = offset + size;
    if (new_size > existing_size) {
        unsigned char *tmp = realloc(existing, new_size);
        if (!tmp) {
            free(existing);
            return -ENOMEM;
        }
        // Zera área expandida
        if (existing_size < new_size) {
            memset(tmp + existing_size, 0, new_size - existing_size);
        }
        existing = tmp;
    } else if (!existing) {
        existing = calloc(1, new_size);
        if (!existing) return -ENOMEM;
    }
    
    memcpy(existing + offset, buf, size);
    
    // Compress
    unsigned char *compressed;
    size_t compressed_len;
    if (compress_data((const char*)existing, new_size, &compressed, &compressed_len) != 0) {
        free(existing);
        return -EIO;
    }
    free(existing);
    
    // Encrypt
    unsigned char *cipher;
    size_t cipher_len;
    unsigned char salt[crypto_pwhash_SALTBYTES];
    unsigned char nonce[crypto_secretbox_NONCEBYTES];
    
    if (encrypt_with_password(password, compressed, compressed_len, 
                              &cipher, &cipher_len, salt, nonce) != 0) {
        free(compressed);
        return -EIO;
    }
    free(compressed);
    
    // Encontra espaço nos pixels
    uint64_t needed_bits = (uint64_t)cipher_len * 8;
    uint64_t place_offset;
    
    // Metadados ocupam início
    uint32_t meta_size = sizeof(struct fs_header) + sizeof(files);
    uint64_t min_offset = (uint64_t)meta_size * 8;
    
    // Se o arquivo já tinha espaço alocado E o novo cabe no antigo, reutiliza
    if (f->stored_size > 0 && (uint64_t)cipher_len <= f->stored_size && f->offset >= min_offset) {
        place_offset = f->offset;
    } else {
        // Precisa encontrar novo espaço
        // IMPORTANTE: marca temporariamente o arquivo atual como não usado
        // para não considerar seu espaço antigo como ocupado
        uint32_t old_stored_size = f->stored_size;
        uint64_t old_offset = f->offset;
        f->stored_size = 0;  // Temporariamente marca como sem espaço alocado
        
        if (find_gap_or_append_bits(needed_bits, &place_offset) != 0) {
            // Restaura valores antigos em caso de erro
            f->stored_size = old_stored_size;
            f->offset = old_offset;
            free(cipher);
            return -ENOSPC;
        }
        
        // Garante que não sobrescreve metadados
        if (place_offset < min_offset) {
            place_offset = min_offset;
        }
        
        // Aqui o espaço antigo do arquivo fica marcado como "lixo"
        // e será reutilizado em futuras escritas
    }
    
    // Escreve via steganografia
    if (stego_write(place_offset, cipher, cipher_len) != 0) {
        free(cipher);
        return -EIO;
    }
    
    // Atualiza metadados
    f->offset = place_offset;
    f->size = new_size;  // IMPORTANTE: tamanho total descomprimido
    f->compressed_size = compressed_len;
    f->stored_size = cipher_len;
    memcpy(f->salt, salt, crypto_pwhash_SALTBYTES);
    memcpy(f->nonce, nonce, crypto_secretbox_NONCEBYTES);
    f->is_encrypted = 1;
    
    uint64_t potential_end = place_offset + needed_bits;
    if (potential_end > next_free_bit_offset) 
        next_free_bit_offset = potential_end;
    
    persist_fs();
    free(cipher);
    
    return size;  // Retorna quantos bytes foram escritos nesta operação
}

static struct fuse_operations bmpfs_oper = {
    .getattr = bmpfs_getattr,
    .readdir = bmpfs_readdir,
    .create  = bmpfs_create,
    .unlink  = bmpfs_unlink,
    .open    = bmpfs_open,
    .read    = bmpfs_read,
    .write   = bmpfs_write,
};

// ---------------------- Main ----------------------

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Uso: %s <imagem.bmp> <ponto_montagem> [opcoes_fuse]\n", argv[0]);
        fprintf(stderr, "\nEste programa monta uma imagem BMP como filesystem usando esteganografia.\n");
        fprintf(stderr, "Os arquivos são comprimidos, criptografados e escondidos nos pixels da imagem.\n");
        return 1;
    }
    
    if (sodium_init() < 0) {
        fprintf(stderr, "Erro: falha ao inicializar libsodium\n");
        return 1;
    }
    
    // Solicita senha
    char *pw = getpass("Senha para criptografia: ");
    if (!pw || strlen(pw) == 0) {
        fprintf(stderr, "Erro: senha não fornecida\n");
        return 1;
    }
    password = strdup(pw);
    
    // Abre arquivo BMP
    bmp_file = fopen(argv[1], "r+b");
    if (!bmp_file) {
        perror("Erro ao abrir imagem BMP");
        free(password);
        return 1;
    }
    
    // Carrega filesystem
    if (load_fs() < 0) {
        fprintf(stderr, "Erro ao carregar filesystem da imagem\n");
        fclose(bmp_file);
        free(password);
        return 1;
    }
    
    // Exibe informações
    printf("=== BMPFS com Esteganografia LSB ===\n");
    printf("Imagem: %s\n", argv[1]);
    printf("Tamanho total: %u bytes\n", total_size);
    printf("Offset dos pixels: %u\n", pixel_data_offset);
    printf("Tamanho área de pixels: %u bytes\n", pixel_data_size);
    printf("Capacidade de armazenamento: %u bytes\n", get_stego_capacity_bytes());
    printf("Arquivos encontrados: %d\n", num_files);
    printf("Montando em: %s\n", argv[2]);
    printf("=====================================\n\n");
    
    // Monta filesystem FUSE (passa apenas mountpoint e opções)
    // argv[0] = programa, argv[1] = imagem (pular), argv[2] = mountpoint
    char *fuse_argv[argc];
    fuse_argv[0] = argv[0];
    for (int i = 2; i < argc; i++) {
        fuse_argv[i-1] = argv[i];
    }
    
    int ret = fuse_main(argc - 1, fuse_argv, &bmpfs_oper, NULL);
    
    // Cleanup
    if (bmp_file) fclose(bmp_file);
    if (password) {
        sodium_memzero(password, strlen(password));
        free(password);
    }
    
    return ret;
}
