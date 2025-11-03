// fs.h
#ifndef FS_H
#define FS_H

#include "globals.h"

struct fs_file_entry* find_file(const char *path);
int find_gap_or_append_bits(uint64_t needed_bits, uint64_t *out_offset);
int load_fs(void);
void persist_fs(void);

#endif

