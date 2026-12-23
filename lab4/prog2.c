#include "library.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>


static void error(const char* msg) {
    write(STDERR_FILENO, msg, strlen(msg));
    exit(EXIT_FAILURE);
}

static e_func *ef;
static pi_func *pif;


static float stub(int x) {
    (void)x;
    return 0.0f;
}

int main(void) {
    void* library = dlopen("./liblib1.dylib", RTLD_LOCAL | RTLD_NOW);
    if (library == NULL) {
        error("failed to load library\n");
    }

    pif = (pi_func *)dlsym(library, "pi");
    if (pif == NULL) {
        const char msg[] = "warning: failed to find pi function implementation\n";
        write(STDERR_FILENO, msg, strlen(msg));
        pif = stub;
    }

    ef = (e_func*)dlsym(library, "e");
    if (ef == NULL) {
        const char msg[] = "warning: failed to find pi function implementation\n";
        write(STDERR_FILENO, msg, strlen(msg));
        ef = stub;
    }

    int func, x, current_lib = 0;
    float result;
    char buffer[256], output[64];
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
        switch(func) {
            case 0:
                if (library != NULL) {
                    dlclose(library);
                }
                current_lib = (current_lib + 1) % 2;
                if (current_lib == 0) {
                    library = dlopen("./liblib1.dylib", RTLD_LOCAL | RTLD_NOW);
                    const char msg[] = "switched to lib1\n";
                    write(STDOUT_FILENO, msg, strlen(msg));
                } else if (current_lib == 1) {
                    library = dlopen("./liblib2.dylib", RTLD_LOCAL | RTLD_NOW);
                    const char msg[] = "switched to lib2\n";
                    write(STDOUT_FILENO, msg, strlen(msg));
                }

                if (library == NULL) {
                    error("failed to load library\n");
                }

                pif = (pi_func*)dlsym(library, "pi");
                if (pif == NULL) {
                    const char msg[] = "warning: failed to find pi function implementation\n";
                    write(STDERR_FILENO, msg, strlen(msg));
                    pif = stub;
                }

                ef = (e_func*)dlsym(library, "e");
                if (ef == NULL) {
                    const char msg[] = "warning: failed to find e function implementation\n";
                    write(STDERR_FILENO, msg, strlen(msg));
                    ef = stub;
                }
                break;
            case 1:
                x = strtol(ptr, &ptr, 10);
                result = pif(x);
                size_t len = snprintf(output, sizeof(output), "result: %.5f\n", result);
                bytes = write(STDOUT_FILENO, output, len);
                if (bytes != len) {
                    error("failed to write to stdout\n");
                }
                break;
            case 2:
                x = strtol(ptr, &ptr, 10);
                result = ef(x);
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
    if (library != NULL) {
        dlclose(library);
    }

    return 0;
}