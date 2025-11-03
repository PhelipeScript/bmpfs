// bmp_utils.c
#include "../headers/globals.h"
#include <stdio.h>

int read_bmp_header() {
    unsigned char header[54];
    fseek(bmp_file, 0, SEEK_SET);
    if (fread(header, 1, 54, bmp_file) != 54) return -1;

    if (header[0] != 'B' || header[1] != 'M') return -1;

    pixel_data_offset = *(uint32_t*)(header + 10);

    fseek(bmp_file, 0, SEEK_END);
    long file_size = ftell(bmp_file);
    if (file_size < 0) return -1;

    total_size = (uint32_t)file_size;
    if (pixel_data_offset >= total_size) return -1;
    pixel_data_size = total_size - pixel_data_offset;

    return 0;
}

