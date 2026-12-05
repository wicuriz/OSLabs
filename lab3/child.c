#include <stdint.h>
#include <stdbool.h>

#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <sys/fcntl.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <signal.h>

#define SHM_SIZE 4096

const char SHM_NAME[] = "/shm";
const char SEM_NAME[] = "/sem";

bool is_prime(long long num) {
    if (num < 2) return false;
    for (long long i = 2; i*i <= num; i++) {
        if (num%i == 0) return false;
    }
    return true;
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        const char msg[] = "child error: file path not provided to child\n";
        write(STDERR_FILENO, msg, sizeof(msg) - 1);
        exit(EXIT_FAILURE);
    }
    const char *filepath = argv[1];


    int shm = shm_open(SHM_NAME, O_RDWR, 0);
    if (shm == -1) {
        const char msg[] = "child error: failed to open SHM\n";
        write(STDERR_FILENO, msg, sizeof(msg)-1);
        _exit(EXIT_FAILURE);
    }

    char *shm_buf = mmap(NULL, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, shm, 0);
    if (shm_buf == MAP_FAILED) {
        const char msg[] = "child error: failed to map SHM\n";
        write(STDERR_FILENO, msg, sizeof(msg)-1);
        _exit(EXIT_FAILURE);
    }

    sem_t *sem = sem_open(SEM_NAME, O_RDWR);
    if (sem == SEM_FAILED) {
        const char msg[] = "child error: failed to open semaphore\n";
        write(STDERR_FILENO, msg, sizeof(msg));
        _exit(EXIT_FAILURE);
    }

    int fd = open(filepath, O_WRONLY | O_TRUNC, 0600);
    if (fd >= 0) close(fd);

    bool running = true;
    while (running) {
        sem_wait(sem);

        uint32_t *length = (uint32_t *)shm_buf;
        char *text = shm_buf + sizeof(uint32_t);

        if (*length == UINT32_MAX) {
            running = false;
        } else if (*length > 0) {
            int number = atoi(text);
            if (number < 0 || is_prime(number)) {
                kill(getppid(), SIGTERM);
                running = false;
            } else {
                int fd = open(filepath, O_WRONLY | O_CREAT | O_APPEND, 0600);
                if (fd < 0) {
                    const char msg[] = "error: failed to open target file\n";
                    write(STDERR_FILENO, msg, sizeof(msg) - 1);
                    sem_post(sem);
                    exit(EXIT_FAILURE);
                }
                ssize_t written = write(fd, text, *length);
                if (written != *length) {
                    const char msg[] = "error: failed to write to file\n";
                    write(STDERR_FILENO, msg, sizeof(msg) - 1);
                    close(fd);
                    sem_post(sem);
                    exit(EXIT_FAILURE);
                }
                close(fd);
            }
            const char msg[] = "CLIENT RECEIVED: ";
            write(STDOUT_FILENO, msg, sizeof(msg) - 1);

            write(STDOUT_FILENO, text, *length);
            *length = 0;
        }

        sem_post(sem);
    }

    sem_close(sem);
    munmap(shm_buf, SHM_SIZE);
    close(shm);
    exit(EXIT_SUCCESS);
}