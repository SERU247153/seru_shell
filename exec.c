#include "shell.h"
#include "exec.h"
#include "io.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

void exec_child(char *argv[], const char *path)
{
    int e;

    execv(path, argv);
    e = errno;
    say(2, "%s: %s\n", path, strerror(e));
    _exit(e == ENOENT ? 127 : 126);
}

int exec_fg(char *argv[], const char *path)
{
    pid_t pid;
    int   st = 0;

    pid = fork();
    if (pid < 0) {
        say(2, "seru_shell: fork: %s\n", strerror(errno));
        return ST_EXIT(1);
    }
    if (pid == 0)
        exec_child(argv, path);

    while (waitpid(pid, &st, 0) < 0) {
        if (errno != EINTR) {
            say(2, "seru_shell: waitpid: %s\n", strerror(errno));
            return ST_EXIT(1);
        }
    }
    if (WIFSIGNALED(st) && WTERMSIG(st) != SIGINT)
        say(2, "%s\n", strsignal(WTERMSIG(st)));
    else if (WIFSIGNALED(st))
        say(1, "\n");
    return st;
}
