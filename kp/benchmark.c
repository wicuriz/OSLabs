#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE

#include "console.h"
#include "buddy.h"
#include "mckusick.h"

#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <sys/mman.h>

#define ARENA_SIZE (32u * 1024u * 1024u)
#define BLOCK_COUNT 10000
#define REQUEST_SIZE 256
#define PAGE_SIZE 4096
#define MCKUSICK_MIN_BLOCK_SIZE 16
#define MCKUSICK_MAX_BLOCK_SIZE 2048

typedef struct {
    size_t alloc_ns;
    size_t free_ns;
    size_t successful_allocations;
    size_t requested_bytes;
    size_t reserved_bytes;
} BenchResult;

typedef struct {
    size_t size;
    int free;
    void *next;
    void *prev;
} BenchmarkBuddyBlock;

static size_t align_up(size_t value) {
    size_t alignment = _Alignof(max_align_t);
    return (value + alignment - 1) / alignment * alignment;
}

static size_t buddy_reserved_size(size_t request_size) {
    size_t needed = align_up(request_size + sizeof(BenchmarkBuddyBlock));
    size_t minimum = align_up(sizeof(BenchmarkBuddyBlock));
    size_t result = 1;

    if (needed < minimum) {
        needed = minimum;
    }

    while (result < needed) {
        result <<= 1;
    }

    return result;
}

static size_t mckusick_reserved_size(size_t request_size) {
    size_t block_size;

    for (block_size = MCKUSICK_MIN_BLOCK_SIZE; block_size <= MCKUSICK_MAX_BLOCK_SIZE; block_size <<= 1) {
        if (request_size <= block_size) {
            return block_size;
        }
    }

    return ((request_size - 1) / PAGE_SIZE + 1) * PAGE_SIZE;
}

static void print_percent(size_t numerator, size_t denominator) {
    if (denominator == 0) {
        console_write("0.00");
        return;
    }

    size_t value = numerator * 10000 / denominator;
    console_write_size(value / 100);
    console_write_char('.');
    if (value % 100 < 10) {
        console_write_char('0');
    }
    console_write_size(value % 100);
}

static size_t elapsed_ns(struct timespec start, struct timespec finish) {
    int64_t seconds = (int64_t)finish.tv_sec - (int64_t)start.tv_sec;
    int64_t nanoseconds = (int64_t)finish.tv_nsec - (int64_t)start.tv_nsec;
    return (size_t)(seconds * 1000000000LL + nanoseconds);
}

static void print_result(const char *name, BenchResult result) {
    console_write("Алгоритм: ");
    console_write(name);

    console_write("\nколичество блоков: ");
    console_write_size(BLOCK_COUNT);

    console_write("\nразмер одного запроса (байт): ");
    console_write_size(REQUEST_SIZE);

    console_write("\nвремя выделения памяти (нс): ");
    console_write_size(result.alloc_ns);

    console_write("\nвремя освобождения памяти (нс): ");
    console_write_size(result.free_ns);

    console_write("\nколичество успешных выделений: ");
    console_write_size(result.successful_allocations);

    console_write("\nсуммарный зарезервированный размер (байт): ");
    console_write_size(result.reserved_bytes);

    console_write("\nвнутренние потери памяти (%): ");
    print_percent(result.reserved_bytes - result.requested_bytes,
                  result.reserved_bytes);

    console_write("\n\n");
}

static BenchResult benchmark_buddy(void) {
    BenchResult result = {0};
    void *memory = mmap(NULL, ARENA_SIZE, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) {
        console_write("mmap failed for buddy allocator\n");
        return result;
    }

    BuddyAllocator *allocator = createBuddyAllocator(memory, ARENA_SIZE);
    if (allocator == NULL) {
        munmap(memory, ARENA_SIZE);
        console_write("could not create buddy allocator\n");
        return result;
    }

    void **blocks = mmap(NULL, BLOCK_COUNT * sizeof(void *),
                         PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANON, -1, 0);
    if (blocks == MAP_FAILED) {
        munmap(memory, ARENA_SIZE);
        console_write("mmap failed for buddy block list\n");
        return result;
    }

    struct timespec start, finish;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < BLOCK_COUNT; i++) {
        blocks[i] = buddyAlloc(allocator, REQUEST_SIZE);
        if (blocks[i] != NULL) {
            result.successful_allocations++;
            result.requested_bytes += REQUEST_SIZE;
            result.reserved_bytes += buddy_reserved_size(REQUEST_SIZE);
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &finish);
    result.alloc_ns = elapsed_ns(start, finish);

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < BLOCK_COUNT; i++) {
        if (blocks[i] != NULL) {
            (void)buddyFree(allocator, blocks[i]);
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &finish);
    result.free_ns = elapsed_ns(start, finish);

    munmap(blocks, BLOCK_COUNT * sizeof(void *));
    munmap(memory, ARENA_SIZE);
    return result;
}

static BenchResult benchmark_mckusick(void) {
    BenchResult result = {0};
    void *memory = mmap(NULL, ARENA_SIZE, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) {
        console_write("mmap failed for McKusick allocator\n");
        return result;
    }

    McKusickAllocator *allocator = createMcKusickAllocator(memory, ARENA_SIZE);
    if (allocator == NULL) {
        munmap(memory, ARENA_SIZE);
        console_write("could not create McKusick allocator\n");
        return result;
    }

    void **blocks = mmap(NULL, BLOCK_COUNT * sizeof(void *),
                         PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (blocks == MAP_FAILED) {
        munmap(memory, ARENA_SIZE);
        console_write("mmap failed for McKusick block list\n");
        return result;
    }

    struct timespec start, finish;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < BLOCK_COUNT; i++) {
        blocks[i] = mckusickAlloc(allocator, REQUEST_SIZE);
        if (blocks[i] != NULL) {
            result.successful_allocations++;
            result.requested_bytes += REQUEST_SIZE;
            result.reserved_bytes += mckusick_reserved_size(REQUEST_SIZE);
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &finish);
    result.alloc_ns = elapsed_ns(start, finish);

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < BLOCK_COUNT; i++) {
        if (blocks[i] != NULL) {
            (void)mckusickFree(allocator, blocks[i]);
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &finish);
    result.free_ns = elapsed_ns(start, finish);

    munmap(blocks, BLOCK_COUNT * sizeof(void *));
    munmap(memory, ARENA_SIZE);
    return result;
}

void run_benchmarks(void) {
    console_write("Сравнение Buddy и McKusick allocator\n");
    console_write("Размер арены: 32 MiB; количество запросов: 10000\n\n");

    print_result("Buddy", benchmark_buddy());
    print_result("McKusick", benchmark_mckusick());
}

int main(void)
{
    run_benchmarks();
    return 0;
}

