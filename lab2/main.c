#include <stdint.h>
#include <stdbool.h>
#include <limits.h>

#include <stdlib.h>
#include <stdio.h>

#include <unistd.h>
#include <pthread.h>

#include <getopt.h>
#include <stddef.h>
#include <string.h>
#include <time.h>

typedef struct {
    unsigned int seed;
    size_t simulations;
    size_t p1_0;
    size_t p2_0;
    size_t k;
    size_t p1_w;
    size_t p2_w;
} ThreadArgs;


static void *work(void *_args) {
    ThreadArgs *args = (ThreadArgs *)_args;
    for (size_t i = 0; i < args->simulations; i++) {
        size_t p1_1 = args -> p1_0;
        size_t p2_1 = args -> p2_0;
        for (size_t j = 0; j < args->k; j++) {
            p1_1 += rand_r(&args->seed) % 6 + 1;
            p1_1 += rand_r(&args->seed) % 6 + 1;
            p2_1 += rand_r(&args->seed) % 6 + 1;
            p2_1 += rand_r(&args->seed) % 6 + 1;
        }
        if (p1_1 > p2_1) args->p1_w++;
        if (p2_1 > p1_1) args->p2_w++;
    }
    return NULL;
}


static void fail(const char *msg) {
    write(STDERR_FILENO, msg,strlen(msg));
    exit(EXIT_FAILURE);
}

int main(int argc, char **argv) {
    size_t n_threads = 0, n_simulations = 10000, k = 0, cur = 1, p1 = 0, p2 = 0;
    int c;
    while ((c = getopt(argc, argv, "t:n:k:c:a:b:")) != -1) {
        switch(c) {
            case 't':
                n_threads = atoi(optarg);
                break;
            case 'n':
                n_simulations = atoi(optarg);
                break;
            case 'k':
                k = atoi(optarg);
                break;
            case 'c':
                cur = atoi(optarg);
                break;
            case 'a':
                p1 = atoi(optarg);
                break;
            case 'b':
                p2 = atoi(optarg);
                break;
        }
    }

    if (n_threads == 0) n_threads = sysconf(_SC_NPROCESSORS_ONLN) - 1;
    if (n_simulations == 0 || k == 0 || cur == 0) {
        fail("invalid arguments\n");
    }
    if (p1 < (cur-1)*2 || p1 > (cur-1)*12 || p2 < (cur-1)*2 || p2 > (cur-1) * 12 || cur > k) {
        fail("impossible state\n");
    }
    k -= (cur - 1);
    if (n_simulations < n_threads) n_threads = n_simulations;
    size_t per_thread = n_simulations / n_threads;
    size_t remainder = n_simulations % n_threads;

    srand((unsigned int)time(NULL));

    ThreadArgs seq_args = {
        .seed = (unsigned)rand(),
        .simulations = n_simulations,
        .p1_0 = p1,
        .p2_0 = p2,
        .k = k,
        .p1_w = 0,
        .p2_w = 0
    };

    struct timespec seq_start, seq_end;
    clock_gettime(CLOCK_MONOTONIC, &seq_start);
    work(&seq_args);
    clock_gettime(CLOCK_MONOTONIC, &seq_end);
    long long seq_ns = (seq_end.tv_sec - seq_start.tv_sec) * 1000000000LL + (seq_end.tv_nsec - seq_start.tv_nsec);
    double seq_ms  = (double)seq_ns / 1000000.0;

    pthread_t *threads = malloc(n_threads * sizeof(pthread_t));
    ThreadArgs *thread_args = malloc(n_threads * sizeof(ThreadArgs));
    if (threads == NULL || thread_args == NULL) {
        fail("malloc failure\n");
    }

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < n_threads; ++i) {

        thread_args[i] = (ThreadArgs){.seed = (unsigned)rand(), .simulations = per_thread + (i < remainder ? 1 : 0),
        .p1_0 = p1, .p2_0 = p2, .k = k, .p1_w = 0, .p2_w = 0};

        if (pthread_create(&threads[i], NULL, work, &thread_args[i]) != 0) {
            fail("failed to create threads\n");
        }
    }

    for (size_t i = 0; i < n_threads; ++i) {
        if (pthread_join(threads[i], NULL) != 0) {
            fail("failed to join threads\n");
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);

    long long elapsed_ns = (end.tv_sec - start.tv_sec) * 1000000000LL + (end.tv_nsec - start.tv_nsec);
    double elapsed_ms  = (double)elapsed_ns / 1000000.0;

    size_t total_p1 = 0;
    size_t total_p2 = 0;
    for (size_t i = 0; i < n_threads; ++i) {
        total_p1 += thread_args[i].p1_w;
        total_p2 += thread_args[i].p2_w;
    }

    double chance_p1 = (double)total_p1 / n_simulations;
    double chance_p2 = (double)total_p2 / n_simulations;

    free(thread_args);
    free(threads);

    char msg[192];

    int len = snprintf(msg, sizeof(msg),
        "Chances to win: \n\tp1 - %.1f%% \n\tp2 - %.1f%%\nTime: %.2f ms\nSeq Time: %.2f ms\n",
        chance_p1*100, chance_p2*100, elapsed_ms, seq_ms);

    ssize_t written = 0;
    written = write(STDOUT_FILENO, msg, len);
    if (written != len) {
        fail("failed to write\n");
    }

    exit(EXIT_SUCCESS);
}