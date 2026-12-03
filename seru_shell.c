#include "shell.h"

static void on_sigint(int sig)
{
    (void)sig;
}

static void set_signals(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGQUIT, &sa, NULL);
    signal(SIGTSTP, SIG_IGN);
}

static int is_builtin(char *name)
{
    return strcmp(name, "exit") == 0 || strcmp(name, "quit") == 0
        || strcmp(name, "cd") == 0 || strcmp(name, "jobs") == 0;
}

static int run_builtin(Command *c, int *quit)
{
    char *dir;

    if (c->in_file != NULL || c->out_file != NULL) {
        fprintf(stderr, "seru_shell: %s: redirection not supported for builtins\n", c->argv[0]);
        return 1;
    }
    if (strcmp(c->argv[0], "exit") == 0 || strcmp(c->argv[0], "quit") == 0) {
        *quit = 1;
        return c->argc > 1 ? atoi(c->argv[1]) : 0;
    }
    if (strcmp(c->argv[0], "cd") == 0) {
        dir = c->argc > 1 ? c->argv[1] : getenv("HOME");
        if (dir == NULL)
            dir = "/";
        if (chdir(dir) != 0) {
            perror("cd");
            return 1;
        }
        return 0;
    }
    job_list();
    return 0;
}

int main(void)
{
    char    line[MAX_LINE];
    char   *words[MAX_COM];
    int     is_op[MAX_COM];
    char   *pathPtr[MAX_PATH];
    Command cmds[MAX_CMD];
    int     n, ncmd, bg, i, ch, len;
    int     status = 0, quit = 0;

    setbuf(stdout, NULL);
    set_signals();
    path_init();
    load_path(pathPtr);
    job_init();

    while (!quit) {
        job_check();
        printf("seru> ");

        errno = 0;
        if (fgets(line, sizeof(line), stdin) == NULL) {
            if (errno == EINTR) {
                clearerr(stdin);
                printf("\n");
                continue;
            }
            printf("\n");
            break;
        }
        len = strlen(line);
        if (len > 0 && line[len - 1] != '\n' && !feof(stdin)) {
            while ((ch = getchar()) != '\n' && ch != EOF)
                ;
            fprintf(stderr, "seru_shell: line too long\n");
            status = 1;
            continue;
        }

        n = tokenize(line, words, is_op);
        if (n < 0) {
            status = 2;
            continue;
        }
        ncmd = make_commands(words, is_op, n, cmds, &bg);
        if (ncmd < 0) {
            status = 2;
            continue;
        }
        if (ncmd == 0)
            continue;

        if (ncmd == 1 && is_builtin(cmds[0].argv[0])) {
            status = run_builtin(&cmds[0], &quit);
            continue;
        }

        load_path(pathPtr);
        for (i = 0; i < ncmd; i++)
            if (!find_command(pathPtr, cmds[i].argv[0], cmds[i].path))
                break;
        if (i < ncmd) {
            printf("Command not found\n");
            status = 127;
            continue;
        }

        if (bg && job_wait_slot() < 0) {
            printf("\n");
            status = 1;
            continue;
        }
        status = run_commands(cmds, ncmd, bg);
    }
    return status;
}
