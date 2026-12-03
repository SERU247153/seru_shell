#ifndef IO_H
#define IO_H

#include <stddef.h>

enum { IN_LONG = -2, IN_INTR = -1, IN_EOF = 0, IN_LINE = 1 };

void say(int fd, const char *fmt, ...);
int  get_line(char *line, size_t size);

#endif
