#include "console.h"
#include <unistd.h>

ssize_t console_read(char *buffer, size_t buffer_size)
{
    if (buffer == NULL || buffer_size == 0)
    {
        return -1;
    }
    return read(STDIN_FILENO, buffer, buffer_size);
}

void console_write(const char *text)
{
    size_t length = 0;

    while (text[length] != '\0')
    {
        length++;
    }

    while (length > 0)
    {
        ssize_t written = write(STDOUT_FILENO, text, length);
        if (written <= 0)
        {
            return;
        }
        text += written;
        length -= (size_t)written;
    }
}

void console_write_char(char value)
{
    write(STDOUT_FILENO, &value, 1);
}

void console_write_size(size_t value)
{
    char buffer[32];
    size_t length = 0;

    do
    {
        buffer[length++] = (char)('0' + value % 10);
        value /= 10;
    }
    while (value > 0);

    while (length > 0)
    {
        length--;
        console_write_char(buffer[length]);
    }
}