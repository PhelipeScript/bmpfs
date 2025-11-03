#include "../headers/globals.h"
#include "../headers/bmp_utils.h"
#include "../headers/stego.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static inline uint32_t metadata_area_start() {
    return BMP_HEADER_SIZE;
}

struct fs_file_entry* find_file(const char *path) {
    const char *fname = path;
    if (path[0] == '/') fname++;
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && strcmp(files[i].name, fname) == 0)
            return &files[i];
    }
    return NULL;
}

// Encontra espaço livre (em bits) na área de steganografia
int find_gap_or_append_bits(uint64_t needed_bits, uint64_t *out_offset) {
    typedef struct { uint64_t off; uint64_t len; } extent;
    extent extents[MAX_FILES];
    int ecnt = 0;
    
    // Coleta todos os arquivos usados
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && files[i].stored_size > 0) {
            extents[ecnt].off = files[i].offset;
            extents[ecnt].len = (uint64_t)files[i].stored_size * 8;
            ecnt++;
        }
    }
    
    // Ordena por offset
    for (int i = 0; i < ecnt; i++) {
        for (int j = i+1; j < ecnt; j++) {
            if (extents[j].off < extents[i].off) {
                extent t = extents[i]; 
                extents[i] = extents[j]; 
                extents[j] = t;
            }
        }
    }
    
    // Calcula offset mínimo (após metadados)
    uint32_t meta_size = sizeof(struct fs_header) + sizeof(files);
    uint64_t min_offset = (uint64_t)meta_size * 8;
    
    // Procura gaps
    uint64_t cur = min_offset;
    for (int i = 0; i < ecnt; i++) {
        // Gap antes deste extent?
        if (extents[i].off > cur) {
            uint64_t gap = extents[i].off - cur;
            if (gap >= needed_bits) {
                *out_offset = cur;
                return 0;
            }
        }
        // Move cursor para depois deste extent
        uint64_t end = extents[i].off + extents[i].len;
        if (end > cur) cur = end;
    }
    
    // Tenta append no final
    uint64_t capacity_bits = (uint64_t)pixel_data_size * BITS_PER_PIXEL_BYTE;
    if (cur + needed_bits <= capacity_bits) {
        *out_offset = cur;
        return 0;
    }
    
    return -1;
}

// ---------------------- Persistence ----------------------

int load_fs() {
    if (read_bmp_header() < 0) return -1;
    
    // Área de metadados fica logo após o header BMP, mas ANTES dos pixels
    // Precisamos ser cuidadosos para não sobrescrever pixels
    // Vamos armazenar metadados nos primeiros bytes dos pixels usando stego
    
    struct fs_header header;
    uint32_t meta_size = sizeof(struct fs_header) + sizeof(files);
    unsigned char *meta_buf = malloc(meta_size);
    if (!meta_buf) return -ENOMEM;
    
    // Tenta ler metadados dos primeiros bits
    if (stego_read(0, meta_buf, meta_size) != 0) {
        // Inicializa FS vazio
        memset(&header, 0, sizeof(header));
        header.magic = 0x424D46;
        header.total_size = total_size;
        header.num_files = 0;
        header.pixel_data_offset = pixel_data_offset;
        header.pixel_data_size = pixel_data_size;
        
        memset(files, 0, sizeof(files));
        num_files = 0;
        
        // Metadados ocupam os primeiros bits
        next_free_bit_offset = (uint64_t)meta_size * 8;
        
        // Salva metadados
        memcpy(meta_buf, &header, sizeof(header));
        memcpy(meta_buf + sizeof(header), files, sizeof(files));
        stego_write(0, meta_buf, meta_size);
        
        free(meta_buf);
        return 0;
    }
    
    // Lê header
    memcpy(&header, meta_buf, sizeof(header));
    
    if (header.magic != 0x424D46) {
        // Inicializa
        header.magic = 0x424D46;
        header.total_size = total_size;
        header.num_files = 0;
        header.pixel_data_offset = pixel_data_offset;
        header.pixel_data_size = pixel_data_size;
        
        memset(files, 0, sizeof(files));
        num_files = 0;
        next_free_bit_offset = (uint64_t)meta_size * 8;
        
        memcpy(meta_buf, &header, sizeof(header));
        memcpy(meta_buf + sizeof(header), files, sizeof(files));
        stego_write(0, meta_buf, meta_size);
        
        free(meta_buf);
        return 0;
    }
    
    // Carrega tabela de arquivos
    memcpy(files, meta_buf + sizeof(header), sizeof(files));
    free(meta_buf);
    
    num_files = 0;
    next_free_bit_offset = (uint64_t)meta_size * 8;
    
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used) {
            num_files++;
            uint64_t end = files[i].offset + (uint64_t)files[i].stored_size * 8;
            if (end > next_free_bit_offset) 
                next_free_bit_offset = end;
        }
    }
    
    return 0;
}

void persist_fs() {
    struct fs_header header;
    header.magic = 0x424D46;
    header.total_size = total_size;
    header.num_files = num_files;
    header.pixel_data_offset = pixel_data_offset;
    header.pixel_data_size = pixel_data_size;
    
    uint32_t meta_size = sizeof(header) + sizeof(files);
    unsigned char *meta_buf = malloc(meta_size);
    if (!meta_buf) return;
    
    memcpy(meta_buf, &header, sizeof(header));
    memcpy(meta_buf + sizeof(header), files, sizeof(files));
    
    stego_write(0, meta_buf, meta_size);
    free(meta_buf);
}
