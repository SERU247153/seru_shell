#include "shell.h"

static void redirect(Command *c)
{
    char msg[300];
    int  fd;

    if (c->in_file != NULL) {
        fd = open(c->in_file, O_RDONLY);
        if (fd < 0) {
            snprintf(msg, sizeof(msg), "seru_shell: %s", c->in_file);
            perror(msg);
            _exit(1);
        }
        dup2(fd, 0);
        close(fd);
    }
    if (c->out_file != NULL) {
        if (c->append)
            fd = open(c->out_file, O_WRONLY | O_CREAT | O_APPEND, 0644);
        else
            fd = open(c->out_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) {
            snprintf(msg, sizeof(msg), "seru_shell: %s", c->out_file);
            perror(msg);
            _exit(1);
        }
        dup2(fd, 1);
        close(fd);
    }
}

int run_commands(Command cmds[], int ncmd, int bg)
{
    int   pipes[MAX_CMD][2];
    pid_t pids[MAX_CMD];
    int   i, j, e, fd, status = 0, code = 0;

    for (i = 0; i < ncmd - 1; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("seru_shell: pipe");
            for (j = 0; j < i; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            return 1;
        }
    }

    for (i = 0; i < ncmd; i++) {
        pids[i] = fork();
        if (pids[i] < 0) {
            perror("seru_shell: fork");
            break;
        }
        if (pids[i] == 0) {
            if (bg) {
                signal(SIGINT, SIG_IGN);
                signal(SIGQUIT, SIG_IGN);
                if (i == 0) {
                    fd = open("/dev/null", O_RDONLY);
                    dup2(fd, 0);
                    close(fd);
                }
            }
            if (i > 0)
                dup2(pipes[i - 1][0], 0);
            if (i < ncmd - 1)
                dup2(pipes[i][1], 1);
            for (j = 0; j < ncmd - 1; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            redirect(&cmds[i]);
            execv(cmds[i].path, cmds[i].argv);
            e = errno;
            perror(cmds[i].path);
            _exit(e == ENOENT ? 127 : 126);
        }
    }

    for (j = 0; j < ncmd - 1; j++) {
        close(pipes[j][0]);
        close(pipes[j][1]);
    }
    ncmd = i;

    if (bg) {
        job_add(pids, ncmd, cmds[0].argv[0]);
        return 0;
    }

    for (i = 0; i < ncmd; i++) {
        while (waitpid(pids[i], &status, 0) < 0 && errno == EINTR)
            ;
        if (i == ncmd - 1) {
            if (WIFEXITED(status))
                code = WEXITSTATUS(status);
            else if (WIFSIGNALED(status))
                code = 128 + WTERMSIG(status);
        }
    }
    if (ncmd > 0 && WIFSIGNALED(status)) {
        if (WTERMSIG(status) == SIGINT)
            printf("\n");
        else
            fprintf(stderr, "%s\n", strsignal(WTERMSIG(status)));
    }
    return code;
}
