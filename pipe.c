#include "shell.h"
#include "pipe.h"
#include "path.h"
#include "exec.h"
#include "io.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

static pid_t                 kids[MAX_STAGE];
static volatile sig_atomic_t nkids;

static void on_cont(int sig)
{
    int e = errno, i;

    (void)sig;
    for (i = 0; i < nkids; i++)
        kill(kids[i], SIGCONT);
    errno = e;
}

static void stage(const Stage *s, int in, int out[2])
{
    const char *path;

    signal(SIGCONT, SIG_DFL);
    if (in >= 0) {
        dup2(in, 0);
        close(in);
    }
    if (out != NULL) {
        close(out[0]);
        dup2(out[1], 1);
        close(out[1]);
    }
    path = path_find(s->argv);
    if (path == NULL) {
        say(2, "%s: Command not found\n", s->argv[0]);
        _exit(127);
    }
    exec_child(s->argv, path, &s->rd);
}

void pipe_runner(const Cmd *c)
{
    struct sigaction sa;
    pid_t            pid[MAX_STAGE];
    int              fd[2], in = -1, i, k, last = c->n - 1, st = ST_EXIT(1), s;

    signal(SIGCHLD, SIG_DFL);
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_cont;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGCONT, &sa, NULL);

    for (i = 0; i < c->n; i++) {
        if (i < last && pipe(fd) < 0) {
            say(2, "seru_shell: pipe: %s\n", strerror(errno));
            break;
        }
        pid[i] = fork();
        if (pid[i] == 0)
            stage(&c->st[i], in, i < last ? fd : NULL);
        if (in >= 0)
            close(in);
        in = -1;
        if (i < last) {
            close(fd[1]);
            in = fd[0];
        }
        if (pid[i] < 0) {
            say(2, "seru_shell: fork: %s\n", strerror(errno));
            break;
        }
        kids[i] = pid[i];
        nkids = i + 1;
    }
    if (in >= 0)
        close(in);

    for (k = 0; k < i; k++) {
        while (waitpid(pid[k], &s, 0) < 0 && errno == EINTR)
            ;
        if (k == last)
            st = s;
    }
    if (WIFSIGNALED(st)) {
        signal(WTERMSIG(st), SIG_DFL);
        raise(WTERMSIG(st));
    }
    _exit(WEXITSTATUS(st));
}
