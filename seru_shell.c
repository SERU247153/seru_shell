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

static int split(char *line, char *com[], int *bg)
{
    char  *save, *t, *last;
    int    n = 0;
    size_t len;

    t = strtok_r(line, " \t", &save);
    for (; t != NULL; t = strtok_r(NULL, " \t", &save)) {
        if (n == MAX_COM - 1) {
            say(2, "seru_shell: too many arguments\n");
            return -1;
        }
        com[n++] = t;
    }
    *bg = 0;
    if (n > 0) {
        last = com[n - 1];
        len = strlen(last);
        if (last[len - 1] == '&') {
            *bg = 1;
            last[len - 1] = '\0';
            if (len == 1)
                n--;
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
        if (n <= 0 || builtin_run(n, com, &st))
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
