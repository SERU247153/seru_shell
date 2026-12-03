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
    signal(SIGTSTP, SIG_IGN);
}

#define OPS " \t&<>|"

static char OP_BG[] = "&", OP_IN[] = "<", OP_OUT[] = ">", OP_APP[] = ">>";
static char OP_PIPE[] = "|";

static int is_op(const char *t)
{
    return t == OP_BG || t == OP_IN || t == OP_OUT || t == OP_APP
        || t == OP_PIPE;
}

static char *take_op(char **rp, char c)
{
    (*rp)++;
    if (c == '|')
        return OP_PIPE;
    if (c == '<')
        return OP_IN;
    if (c == '>' && **rp == '>') {
        (*rp)++;
        return OP_APP;
    }
    if (c == '>')
        return OP_OUT;
    return OP_BG;
}

static int syntax(const char *what)
{
    say(2, "seru_shell: syntax error%s\n", what);
    return -1;
}

static int tokenize(char *line, char *com[])
{
    char *r = line, *w = line;
    char  q, c;
    int   n = 0;

    for (;;) {
        while (*r == ' ' || *r == '\t')
            r++;
        if (*r == '\0')
            break;
        if (n == MAX_COM - 1) {
            say(2, "seru_shell: too many arguments\n");
            return -1;
        }
        if (strchr(OPS + 2, *r) != NULL) {
            com[n++] = take_op(&r, *r);
            continue;
        }
        com[n++] = w;
        q = 0;
        while (*r != '\0' && (q != 0 || strchr(OPS, *r) == NULL)) {
            if (q == 0 && (*r == '"' || *r == '\''))
                q = *r;
            else if (*r == q)
                q = 0;
            else
                *w++ = *r;
            r++;
        }
        if (q != 0)
            return syntax(": unterminated quote");
        c = *r;
        *w++ = '\0';
        if (c == '\0')
            break;
        if (c == ' ' || c == '\t') {
            r++;
            continue;
        }
        if (n == MAX_COM - 1) {
            say(2, "seru_shell: too many arguments\n");
            return -1;
        }
        com[n++] = take_op(&r, c);
    }
    com[n] = NULL;
    return n;
}

static int take_redir(char *com[], int n, Redir *rd)
{
    int   i, k = 0;
    char *t;

    memset(rd, 0, sizeof *rd);
    for (i = 0; i < n; i++) {
        t = com[i];
        if (t == OP_IN || t == OP_OUT || t == OP_APP) {
            if (i + 1 >= n || is_op(com[i + 1]))
                return syntax(t == OP_IN ? " near '<'" : " near '>'");
            if (t == OP_IN) {
                rd->in = com[++i];
            } else {
                rd->out = com[++i];
                rd->append = (t == OP_APP);
            }
            continue;
        }
        com[k++] = t;
    }
    com[k] = NULL;
    if (k == 0 && (rd->in != NULL || rd->out != NULL))
        return syntax(": missing command");
    return k;
}

static int split(char *line, char *com[], Cmd *c)
{
    int n, i, k, start = 0;

    c->bg = 0;
    c->n = 0;
    c->path = NULL;
    n = tokenize(line, com);
    if (n <= 0)
        return n;
    if (com[n - 1] == OP_BG) {
        c->bg = 1;
        com[--n] = NULL;
    }
    if (n == 0)
        return 0;
    for (i = 0; i <= n; i++) {
        if (i < n && com[i] == OP_BG)
            return syntax(" near '&'");
        if (i < n && com[i] != OP_PIPE)
            continue;
        if (i == start)
            return syntax(" near '|'");
        if (c->n == MAX_STAGE) {
            say(2, "seru_shell: too many pipeline stages\n");
            return -1;
        }
        com[i] = NULL;
        k = take_redir(&com[start], i - start, &c->st[c->n].rd);
        if (k < 0)
            return -1;
        c->st[c->n].argv = &com[start];
        c->st[c->n].argc = k;
        c->n++;
        start = i + 1;
    }
    return c->n;
}

static void prompt(void)
{
    say(1, "seru> ");
}

int main(void)
{
    char        line[MAX_LINE];
    char       *com[MAX_COM];
    char      **argv;
    Cmd         cmd;
    int         n, r, st = 0;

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

        n = split(line, com, &cmd);
        if (n < 0) {
            st = ST_EXIT(2);
            continue;
        }
        if (n == 0)
            continue;

        argv = cmd.st[0].argv;
        if (cmd.n == 1 && builtin_is(argv[0])) {
            if (cmd.st[0].rd.in != NULL || cmd.st[0].rd.out != NULL) {
                say(2, "seru_shell: %s: redirection not supported for builtins\n", argv[0]);
                st = ST_EXIT(1);
            } else {
                builtin_run(cmd.st[0].argc, argv, &st);
            }
            continue;
        }
        if (cmd.n == 1) {
            cmd.path = path_find(argv);
            if (cmd.path == NULL) {
                say(1, "Command not found\n");
                st = ST_EXIT(127);
                continue;
            }
        } else {
            path_refresh();
        }
        st = cmd.bg ? job_bg(&cmd) : exec_fg(&cmd);
    }
    job_cleanup();
    return (st >> 8) & 0xff;
}
