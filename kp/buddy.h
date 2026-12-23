#ifndef BUDDY_H
#define BUDDY_H
#include <stddef.h>

typedef struct BuddyAllocator BuddyAllocator;

BuddyAllocator *createBuddyAllocator(void *memory, size_t memory_size);
void* buddyAlloc(BuddyAllocator * allocator, size_t block_size);
void* buddyFree(BuddyAllocator * allocator, void * block_ptr);
void* buddyDestroy(BuddyAllocator * allocator);


#endif