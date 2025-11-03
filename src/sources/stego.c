#include "../headers/globals.h"
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>


// Capacidade total em bytes que podemos armazenar nos pixels
uint32_t get_stego_capacity_bytes() {
    // Cada byte de pixel pode armazenar BITS_PER_PIXEL_BYTE bits
    // Logo: (pixel_data_size * BITS_PER_PIXEL_BYTE) / 8 bytes
    uint64_t capacity_bits = (uint64_t)pixel_data_size * BITS_PER_PIXEL_BYTE;
    return (uint32_t)(capacity_bits / 8);
}

// Escreve dados nos bits menos significativos dos pixels
int stego_write(uint64_t bit_offset, const unsigned char *data, size_t data_len) {
    if (data_len == 0) return 0;
    
    uint64_t total_bits_needed = (uint64_t)data_len * 8;
    uint64_t capacity_bits = (uint64_t)pixel_data_size * BITS_PER_PIXEL_BYTE;
    
    // Verifica se cabe
    if (bit_offset + total_bits_needed > capacity_bits) {
        return -ENOSPC;
    }
    
    // Aloca buffer para região afetada dos pixels
    uint64_t start_byte = bit_offset / BITS_PER_PIXEL_BYTE;
    uint64_t end_byte = (bit_offset + total_bits_needed + BITS_PER_PIXEL_BYTE - 1) / BITS_PER_PIXEL_BYTE;
    uint64_t region_size = end_byte - start_byte;
    
    unsigned char *pixel_region = malloc(region_size);
    if (!pixel_region) return -ENOMEM;
    
    // Lê região de pixels
    if (fseek(bmp_file, pixel_data_offset + start_byte, SEEK_SET) != 0) {
        free(pixel_region);
        return -EIO;
    }
    if (fread(pixel_region, 1, region_size, bmp_file) != region_size) {
        free(pixel_region);
        return -EIO;
    }
    
    // Embutir dados bit a bit
    uint64_t current_bit = bit_offset;
    for (size_t i = 0; i < data_len; i++) {
        unsigned char byte = data[i];
        for (int bit = 7; bit >= 0; bit--) {
            int bit_value = (byte >> bit) & 1;
            
            // Calcula posição no pixel
            uint64_t pixel_byte_idx = current_bit / BITS_PER_PIXEL_BYTE;
            int bit_in_pixel = current_bit % BITS_PER_PIXEL_BYTE;
            
            uint64_t local_idx = pixel_byte_idx - start_byte;
            
            // Limpa e seta o bit apropriado
            int pixel_bit_pos = bit_in_pixel; // LSB primeiro
            pixel_region[local_idx] &= ~(1 << pixel_bit_pos);
            pixel_region[local_idx] |= (bit_value << pixel_bit_pos);
            
            current_bit++;
        }
    }
    
    // Escreve de volta
    if (fseek(bmp_file, pixel_data_offset + start_byte, SEEK_SET) != 0) {
        free(pixel_region);
        return -EIO;
    }
    if (fwrite(pixel_region, 1, region_size, bmp_file) != region_size) {
        free(pixel_region);
        return -EIO;
    }
    
    free(pixel_region);
    fflush(bmp_file);
    return 0;
}

// Lê dados dos bits menos significativos dos pixels
int stego_read(uint64_t bit_offset, unsigned char *data, size_t data_len) {
    if (data_len == 0) return 0;
    
    uint64_t total_bits_needed = (uint64_t)data_len * 8;
    uint64_t capacity_bits = (uint64_t)pixel_data_size * BITS_PER_PIXEL_BYTE;
    
    if (bit_offset + total_bits_needed > capacity_bits) {
        return -EIO;
    }
    
    // Aloca buffer para região de pixels
    uint64_t start_byte = bit_offset / BITS_PER_PIXEL_BYTE;
    uint64_t end_byte = (bit_offset + total_bits_needed + BITS_PER_PIXEL_BYTE - 1) / BITS_PER_PIXEL_BYTE;
    uint64_t region_size = end_byte - start_byte;
    
    unsigned char *pixel_region = malloc(region_size);
    if (!pixel_region) return -ENOMEM;
    
    // Lê região de pixels
    if (fseek(bmp_file, pixel_data_offset + start_byte, SEEK_SET) != 0) {
        free(pixel_region);
        return -EIO;
    }
    if (fread(pixel_region, 1, region_size, bmp_file) != region_size) {
        free(pixel_region);
        return -EIO;
    }
    
    // Extrai dados bit a bit
    uint64_t current_bit = bit_offset;
    for (size_t i = 0; i < data_len; i++) {
        unsigned char byte = 0;
        for (int bit = 7; bit >= 0; bit--) {
            uint64_t pixel_byte_idx = current_bit / BITS_PER_PIXEL_BYTE;
            int bit_in_pixel = current_bit % BITS_PER_PIXEL_BYTE;
            
            uint64_t local_idx = pixel_byte_idx - start_byte;
            
            int bit_value = (pixel_region[local_idx] >> bit_in_pixel) & 1;
            byte |= (bit_value << bit);
            
            current_bit++;
        }
        data[i] = byte;
    }
    
    free(pixel_region);
    return 0;
}
