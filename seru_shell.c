#include "shell.h"
#include "io.h"
#include "path.h"
#include "exec.h"
#include "job.h"
#include "builtin.h"

#include <string.h>

volatile sig_atomic_t g_intr;
int g_exit;

static void on_int(int sig)
{
    (void)sig;
    g_intr = 1;
}

static void set_signals(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_int;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGQUIT, &sa, NULL);
}

static char OP_BG[] = "&";

static int split(char *line, char *com[], int *bg)
{
    char *r = line, *w = line;
    char  q, c;
    int   n = 0, i;

    *bg = 0;
    for (;;) {
        while (*r == ' ' || *r == '\t')
            r++;
        if (*r == '\0')
            break;
        if (n == MAX_COM - 1) {
            say(2, "seru_shell: too many arguments\n");
            return -1;
        }
        if (*r == '&') {
            com[n++] = OP_BG;
            r++;
            continue;
        }
        com[n++] = w;
        q = 0;
        while (*r != '\0' && (q != 0 || strchr(" \t&", *r) == NULL)) {
            if (q == 0 && (*r == '"' || *r == '\''))
                q = *r;
            else if (*r == q)
                q = 0;
            else
                *w++ = *r;
            r++;
        }
        if (q != 0) {
            say(2, "seru_shell: syntax error: unterminated quote\n");
            return -1;
        }
        c = *r;
        *w++ = '\0';
        if (c == '\0')
            break;
        r++;
        if (c == '&')
            com[n++] = OP_BG;
    }
    if (n > 0 && com[n - 1] == OP_BG) {
        *bg = 1;
        n--;
    }
    for (i = 0; i < n; i++) {
        if (com[i] == OP_BG) {
            say(2, "seru_shell: syntax error near '&'\n");
            return -1;
        }
    }
    com[n] = NULL;
    return n;
}

static void prompt(void)
{
    say(1, "seru> ");
}

int main(void)
{
    char        line[MAX_LINE];
    char       *com[MAX_COM];
    const char *path;
    int         n, bg, r, st = 0;

    path_init();
    job_init();
    set_signals();

    while (!g_exit) {
        job_report();
        prompt();
        r = get_line(line, sizeof line);
        if (r == IN_EOF) {
            say(1, "\n");
            break;
        }
        if (r == IN_INTR) {
            say(1, "\n");
            continue;
        }
        if (r == IN_LONG) {
            say(2, "seru_shell: line too long\n");
            st = ST_EXIT(1);
            continue;
        }

        n = split(line, com, &bg);
        if (n < 0) {
            st = ST_EXIT(2);
            continue;
        }
        if (n == 0 || builtin_run(n, com, &st))
            continue;

        path = path_find(com);
        if (path == NULL) {
            say(1, "Command not found\n");
            st = ST_EXIT(127);
            continue;
        }
        st = bg ? job_bg(com, path) : exec_fg(com, path);
    }
    return (st >> 8) & 0xff;
}
