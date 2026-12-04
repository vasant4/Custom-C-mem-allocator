#ifndef MYALLOC_H
#define MYALLOC_H

#include <stddef.h>

void *my_malloc(size_t size);
void *my_calloc(size_t num, size_t size);
void *my_realloc(void *ptr, size_t size);
void my_free(void *ptr);
void dump_blocks(void);
int check_invariants(void);

#endif
