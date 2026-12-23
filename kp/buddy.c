#include "buddy.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_ORDER (sizeof(size_t) * 8)
#define ALIGNMENT _Alignof(max_align_t)
#define ALIGN(value) (((value) + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT)
#define MIN_BLOCK ALIGN(sizeof(Block))

typedef struct Block {
    size_t size;
    int free;
    struct Block *next;
    struct Block *prev;
} Block;

struct BuddyAllocator {
    uint8_t *pool;
    size_t pool_size;
    size_t min_block_size;
    int min_order;
    int max_order;

    Block *free_lists[MAX_ORDER + 1];
};

static bool is_pow2(size_t x) {
    return x != 0 && (x & (x - 1)) == 0;
}

static int order(size_t x) {
    int ord = 0;
    while ((size_t)1 << ord < x) {
        ord++;
    }
    return ord;
}

static void list_push(BuddyAllocator *allocator, Block *block, int ord) {
    block->free = 1;
    block->prev = NULL;
    block->next = allocator->free_lists[ord];
    if (block->next != NULL) {
        block->next->prev = block;
    }
    allocator->free_lists[ord] = block;
}

static void list_remove(BuddyAllocator *allocator, Block *block, int ord) {
    if (block->prev != NULL) {
        block->prev->next = block->next;
    } else {
        allocator->free_lists[ord] = block->next;
    }

    if (block->next != NULL) {
        block->next->prev = block->prev;
    }
    block->prev = NULL;
    block->next = NULL;
    block->free = 0;
}

BuddyAllocator *createBuddyAllocator(void *memory, size_t memory_size) {
    if (memory == NULL || memory_size <= ALIGN(sizeof(BuddyAllocator)) + MIN_BLOCK) {
        return NULL;
    }

    BuddyAllocator *allocator = (BuddyAllocator *)memory;
    size_t offset = ALIGN(sizeof(BuddyAllocator));
    size_t available = memory_size - offset;
    size_t managed_size = 1;

    while (managed_size <= available / 2) {
        managed_size <<= 1;
    }

    if (managed_size < MIN_BLOCK) {
        return NULL;
    }

    allocator->pool = (uint8_t *)memory + offset;
    allocator->pool_size = managed_size;
    allocator->min_block_size = MIN_BLOCK;
    allocator->min_order = order(MIN_BLOCK);
    allocator->max_order = order(managed_size);

    for (size_t i = 0; i <= MAX_ORDER; i++) {
        allocator->free_lists[i] = NULL;
    }

    Block *first = (Block *)allocator->pool;
    first->size = managed_size;
    first->prev = NULL;
    first->next = NULL;
    list_push(allocator, first, allocator->max_order);
    return allocator;
}

void *buddyAlloc(BuddyAllocator *allocator, size_t block_size) {
    if (allocator == NULL || block_size == 0) {
        return NULL;
    }

    size_t needed = ALIGN(block_size + sizeof(Block));
    if (needed < allocator->min_block_size) {
        needed = allocator->min_block_size;
    }

    int target = order(needed);
    if (target < allocator->min_order) {
        target = allocator->min_order;
    }
    if (target > allocator->max_order) {
        return NULL;
    }

    int cur = target;
    while (cur <= allocator->max_order && allocator->free_lists[cur] == NULL) {
        cur++;
    }
    if (cur > allocator->max_order) {
        return NULL;
    }

    Block *block = allocator->free_lists[cur];
    list_remove(allocator, block, cur);

    while (cur > target) {
        cur--;
        size_t half = block->size >> 1;
        Block *buddy = (Block *)((uint8_t *)block + half);
        buddy->size = half;
        list_push(allocator, buddy, cur);
        block->size = half;
    }

    block->free = 0;
    return (uint8_t *)block + ALIGN(sizeof(Block));
}

void *buddyFree(BuddyAllocator *allocator, void *block_ptr) {
    if (allocator == NULL || block_ptr == NULL) {
        return block_ptr;
    }

    size_t header = ALIGN(sizeof(Block));
    if ((uint8_t *)block_ptr < allocator->pool + header ||
        (uint8_t *)block_ptr > allocator->pool + allocator->pool_size) {
        return block_ptr;
    }

    Block *block = (Block *)((uint8_t *)block_ptr - header);
    if (!is_pow2(block->size) || block->free) {
        return block_ptr;
    }
    block->free = 1;

    int cur = order(block->size);

    while (cur < allocator->max_order) {
        size_t offset = (size_t)((uint8_t *)block - allocator->pool);
        size_t buddy_offset = offset ^ block->size;
        if (buddy_offset + block->size > allocator->pool_size) {
            break;
        }

        Block *buddy = (Block *)(allocator->pool + buddy_offset);
        if (!buddy->free || buddy->size != block->size) {
            break;
        }

        list_remove(allocator, buddy, cur);
        if (buddy_offset < offset) {
            block = buddy;
        }
        cur++;
        block->size <<= 1;
    }

    list_push(allocator, block, cur);
    return NULL;
}

void *buddyDestroy(BuddyAllocator *allocator) {
    (void)allocator;
    return NULL;
}