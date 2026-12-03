#include "shell.h"
#include "pipe.h"
#include "path.h"
#include "exec.h"
#include "io.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

static void stage(const Stage *s, int in, int out[2])
{
    const char *path;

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
    pid_t pid[MAX_STAGE];
    int   fd[2], in = -1, i, k, last = c->n - 1, st = ST_EXIT(1), s;

    signal(SIGCHLD, SIG_DFL);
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
