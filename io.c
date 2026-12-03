#include "shell.h"
#include "io.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>

void say(int fd, const char *fmt, ...)
{
    char    buf[512];
    va_list ap;
    int     n;

    va_start(ap, fmt);
    n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    if (n >= (int)sizeof buf)
        n = sizeof buf - 1;
    while (write(fd, buf, n) < 0 && errno == EINTR)
        ;
}

static char   rbuf[4096];
static size_t rlen, rpos;

int get_line(char *line, size_t size)
{
    size_t  n = 0;
    int     over = 0;
    ssize_t r;
    char    c;

    for (;;) {
        if (rpos == rlen) {
            r = read(0, rbuf, sizeof rbuf);
            if (r < 0)
                return errno == EINTR ? IN_INTR : IN_EOF;
            if (r == 0 && n == 0)
                return IN_EOF;
            if (r == 0)
                break;
            rlen = (size_t)r;
            rpos = 0;
        }
        c = rbuf[rpos++];
        if (c == '\n')
            break;
        if (n + 1 < size)
            line[n++] = c;
        else
            over = 1;
    }
    line[n] = '\0';
    return over ? IN_LONG : IN_LINE;
}
