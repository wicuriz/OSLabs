#include "mckusick.h"

#include <stddef.h>
#include <stdint.h>

#define PAGE_SIZE 4096
#define CLASS_COUNT 8
#define MIN_BLOCK_SIZE 16
#define NO_PAGE ((size_t)-1)

typedef struct Page {
    int type;
    size_t class_index;
    size_t run_length;
} Page;

typedef struct SizeClass {
    size_t block_size;
    void *free_list;
} SizeClass;

struct McKusickAllocator {
    uint8_t *pool;
    size_t page_count;
    Page *pages;
    SizeClass classes[CLASS_COUNT];
};

static size_t find_free_pages(McKusickAllocator *allocator, size_t count) {
    size_t i;

    for (i = 0; i + count <= allocator->page_count; i++) {
        size_t j;
        for (j = 0; j < count; j++) {
            if (allocator->pages[i + j].type != 0) {
                break;
            }
        }
        if (j == count) {
            return i;
        }
        i += j;
    }

    return NO_PAGE;
}

static void create_small_page(McKusickAllocator *allocator, size_t page_index, size_t class_index) {
    SizeClass *size_class = &allocator->classes[class_index];
    uint8_t *page = allocator->pool + page_index * PAGE_SIZE;
    size_t count = PAGE_SIZE / size_class->block_size;
    size_t i;

    allocator->pages[page_index].type = 1;
    allocator->pages[page_index].class_index = class_index;

    for (i = 0; i < count; i++) {
        void *block = page + i * size_class->block_size;
        *(void **)block = size_class->free_list;
        size_class->free_list = block;
    }
}

McKusickAllocator *createMcKusickAllocator(void *memory, size_t memory_size) {
    uintptr_t address;
    size_t padding;
    uint8_t *base;
    size_t available;
    size_t page_count;
    size_t metadata_size;
    size_t pool_offset;
    size_t i;
    McKusickAllocator *allocator;

    if (memory == NULL) {
        return NULL;
    }

    address = (uintptr_t)memory;
    padding = (_Alignof(max_align_t) - address % _Alignof(max_align_t)) %
              _Alignof(max_align_t);
    if (padding >= memory_size) {
        return NULL;
    }

    base = (uint8_t *)memory + padding;
    available = memory_size - padding;
    if (available <= sizeof(McKusickAllocator)) {
        return NULL;
    }

    page_count = (available - sizeof(McKusickAllocator)) /
                 (PAGE_SIZE + sizeof(Page));

    while (page_count > 0) {
        metadata_size = sizeof(McKusickAllocator) + page_count * sizeof(Page);
        pool_offset = (metadata_size + _Alignof(max_align_t) - 1) /
                      _Alignof(max_align_t) * _Alignof(max_align_t);
        if (pool_offset + page_count * PAGE_SIZE <= available) {
            break;
        }
        page_count--;
    }

    if (page_count == 0) {
        return NULL;
    }

    allocator = (McKusickAllocator *)base;
    allocator->page_count = page_count;
    allocator->pages = (Page *)(base + sizeof(McKusickAllocator));
    allocator->pool = base + pool_offset;

    for (i = 0; i < page_count; i++) {
        allocator->pages[i].type = 0;
        allocator->pages[i].class_index = 0;
        allocator->pages[i].run_length = 0;
    }

    for (i = 0; i < CLASS_COUNT; i++) {
        allocator->classes[i].block_size = MIN_BLOCK_SIZE << i;
        allocator->classes[i].free_list = NULL;
    }

    return allocator;
}

void *mckusickAlloc(McKusickAllocator *allocator, size_t block_size) {
    size_t class_index;

    if (allocator == NULL || block_size == 0) {
        return NULL;
    }

    for (class_index = 0; class_index < CLASS_COUNT; class_index++) {
        SizeClass *size_class = &allocator->classes[class_index];

        if (block_size <= size_class->block_size) {
            if (size_class->free_list == NULL) {
                size_t page_index = find_free_pages(allocator, 1);
                if (page_index == NO_PAGE) {
                    return NULL;
                }
                create_small_page(allocator, page_index, class_index);
            }

            {
                void *block = size_class->free_list;
                size_class->free_list = *(void **)block;
                return block;
            }
        }
    }

    {
        size_t pages_needed;
        size_t page_index;
        if (block_size > allocator->page_count * PAGE_SIZE) {
            return NULL;
        }
        pages_needed = (block_size + PAGE_SIZE - 1) / PAGE_SIZE;
        page_index = find_free_pages(allocator, pages_needed);
        size_t i;

        if (page_index == NO_PAGE) {
            return NULL;
        }

        allocator->pages[page_index].type = 2;
        allocator->pages[page_index].run_length = pages_needed;
        for (i = 1; i < pages_needed; i++) {
            allocator->pages[page_index + i].type = 3;
        }

        return allocator->pool + page_index * PAGE_SIZE;
    }
}

void *mckusickFree(McKusickAllocator *allocator, void *block_ptr) {
    size_t offset;
    size_t page_index;
    Page *page;

    if (allocator == NULL || block_ptr == NULL) {
        return block_ptr;
    }

    if ((uint8_t *)block_ptr < allocator->pool ||
        (uint8_t *)block_ptr >= allocator->pool + allocator->page_count * PAGE_SIZE) {
        return block_ptr;
    }

    offset = (size_t)((uint8_t *)block_ptr - allocator->pool);
    page_index = offset / PAGE_SIZE;
    page = &allocator->pages[page_index];

    if (page->type == 1) {
        SizeClass *size_class = &allocator->classes[page->class_index];
        *(void **)block_ptr = size_class->free_list;
        size_class->free_list = block_ptr;
        return NULL;
    }

    if (page->type == 2 && offset % PAGE_SIZE == 0) {
        size_t i;
        for (i = 0; i < page->run_length; i++) {
            allocator->pages[page_index + i].type = 0;
            allocator->pages[page_index + i].run_length = 0;
        }
        return NULL;
    }

    return block_ptr;
}

void *mckusickDestroy(McKusickAllocator *allocator) {
    (void)allocator;
    return NULL;
}
