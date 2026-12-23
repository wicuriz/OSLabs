#include "library.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>


static void error(const char* msg) {
    write(STDERR_FILENO, msg, strlen(msg));
    exit(EXIT_FAILURE);
}

int main(void) {
    int func, x;
    float result;
    char buffer[256];
    char output[64];
    while(true) {
        if (write(STDOUT_FILENO, ">>> ", 4) == -1) {
            error("failed to write to stdout\n");
        }

        ssize_t bytes = read(STDIN_FILENO, buffer, sizeof(buffer) - 1);
        if (bytes == -1) {
            error("failed to read from stdin\n");
        }
        if (bytes == 0) {
            break;
        }

        buffer[bytes] = '\0';
        char* ptr = buffer;
        func = strtol(ptr, &ptr, 10);

        switch (func) {
            case 1:
                x = strtol(ptr, &ptr, 10);
                result = pi(x);
                size_t len = snprintf(output, sizeof(output), "result: %.5f\n", result);
                bytes = write(STDOUT_FILENO, output, len);
                if (bytes != len) {
                    error("failed to write to stdout\n");
                }
                break;
            case 2:
                x = strtol(ptr, &ptr, 10);
                result = e(x);
                len = snprintf(output, sizeof(output), "result: %.5f\n", result);
                bytes = write(STDOUT_FILENO, output, len);
                if (bytes != len) {
                    error("failed to write to stdout\n");
                }
                break;
            default:
                error("unknown command\n");
        }
    }

    return 0;
}