#ifndef CONSOLE_H
#define CONSOLE_H

#include <stddef.h>
#include <sys/types.h>

ssize_t console_read(char *buffer, size_t buffer_size);
void console_write(const char *text);
void console_write_size(size_t value);
void console_write_char(char value);

#endif