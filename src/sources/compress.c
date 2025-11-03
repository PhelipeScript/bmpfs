#include "../headers/compress.h"
#include <zlib.h>
#include <stdlib.h>
#include <errno.h>

int compress_data(const char *input, size_t input_size, unsigned char **output, size_t *output_size) {
    uLongf bound = compressBound(input_size);
    *output = malloc(bound);
    if (!*output) return -ENOMEM;
    int ret = compress2(*output, &bound, (const Bytef *)input, input_size, Z_BEST_COMPRESSION);
    if (ret != Z_OK) {
        free(*output);
        return -EIO;
    }
    *output_size = (size_t)bound;
    return 0;
}

int decompress_data(const unsigned char *input, size_t input_size, unsigned char **output, size_t output_size) {
    *output = malloc(output_size);
    if (!*output) return -ENOMEM;
    uLongf dest_len = output_size;
    int ret = uncompress(*output, &dest_len, input, input_size);
    if (ret != Z_OK) {
        free(*output);
        return -EIO;
    }
    return (int)dest_len;
}
