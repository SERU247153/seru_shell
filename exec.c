#include "shell.h"
#include "exec.h"
#include "io.h"
#include "pipe.h"
#include "job.h"

#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

static int redirect(const char *file, int flags, int target)
{
    int fd = open(file, flags, 0644);

    if (fd < 0) {
        say(2, "seru_shell: %s: %s\n", file, strerror(errno));
        return -1;
    }
    if (fd != target) {
        dup2(fd, target);
        close(fd);
    }
    return 0;
}

void exec_child(char *argv[], const char *path, const Redir *rd)
{
    int e;

    if (rd->in != NULL && redirect(rd->in, O_RDONLY, 0) < 0)
        _exit(1);
    if (rd->out != NULL
        && redirect(rd->out, O_WRONLY | O_CREAT
                    | (rd->append ? O_APPEND : O_TRUNC), 1) < 0)
        _exit(1);
    execv(path, argv);
    e = errno;
    say(2, "%s: %s\n", path, strerror(e));
    _exit(e == ENOENT ? 127 : 126);
}

void run_child(const Cmd *c)
{
    if (c->n == 1)
        exec_child(c->st[0].argv, c->path, &c->st[0].rd);
    pipe_runner(c);
}

int wait_fg(pid_t pid, const char *name)
{
    int st = 0;

    for (;;) {
        if (waitpid(pid, &st, WUNTRACED) < 0) {
            if (errno == EINTR)
                continue;
            say(2, "seru_shell: waitpid: %s\n", strerror(errno));
            return ST_EXIT(1);
        }
        if (!WIFSTOPPED(st))
            break;
        if (job_stop(pid, name) == 0)
            return ST_EXIT(128 + WSTOPSIG(st));
        kill(pid, SIGCONT);
    }
    if (WIFSIGNALED(st) && WTERMSIG(st) != SIGINT)
        say(2, "%s\n", strsignal(WTERMSIG(st)));
    else if (WIFSIGNALED(st))
        say(1, "\n");
    return st;
}

int exec_fg(const Cmd *c)
{
    pid_t pid;

    pid = fork();
    if (pid < 0) {
        say(2, "seru_shell: fork: %s\n", strerror(errno));
        return ST_EXIT(1);
    }
    if (pid == 0) {
        signal(SIGTSTP, SIG_DFL);
        run_child(c);
    }
    return wait_fg(pid, c->st[0].argv[0]);
}
