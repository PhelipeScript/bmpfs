// stego.h
#ifndef STEGO_H
#define STEGO_H

#include <stddef.h>
#include <stdint.h>

uint32_t get_stego_capacity_bytes(void);
int stego_write(uint64_t bit_offset, const unsigned char *data, size_t data_len);
int stego_read(uint64_t bit_offset, unsigned char *data, size_t data_len);

#endif

