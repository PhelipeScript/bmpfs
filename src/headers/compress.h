// compress.h
#ifndef COMPRESS_H
#define COMPRESS_H

#include <stddef.h>

int compress_data(const char *input, size_t input_size, unsigned char **output, size_t *output_size);
int decompress_data(const unsigned char *input, size_t input_size, unsigned char **output, size_t output_size);

#endif

