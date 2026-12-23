#ifndef MCKUSICK_H
#define MCKUSICK_H

#include <stddef.h>

typedef struct McKusickAllocator McKusickAllocator;

McKusickAllocator *createMcKusickAllocator(void *memory, size_t memory_size);
void *mckusickAlloc(McKusickAllocator *allocator, size_t block_size);
void *mckusickFree(McKusickAllocator *allocator, void *block_ptr);
void *mckusickDestroy(McKusickAllocator *allocator);

#endif
