#include "shell.h"
#include "builtin.h"
#include "job.h"
#include "io.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int bi_exit(int argc, char *argv[])
{
    g_exit = 1;
    return argc > 1 ? ST_EXIT(atoi(argv[1])) : 0;
}

static int bi_cd(int argc, char *argv[])
{
    const char *dir = argc > 1 ? argv[1] : getenv("HOME");

    if (dir == NULL)
        dir = "/";
    if (chdir(dir) != 0) {
        say(2, "cd: %s\n", strerror(errno));
        return ST_EXIT(1);
    }
    return 0;
}

static int bi_jobs(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    job_list();
    return 0;
}

static int bi_fg(int argc, char *argv[])
{
    return job_fg(argc, argv);
}

static int bi_bg(int argc, char *argv[])
{
    return job_bg_resume(argc, argv);
}

static const struct {
    const char *name;
    int (*fn)(int argc, char *argv[]);
} table[] = {
    { "exit", bi_exit }, { "quit", bi_exit },
    { "cd",   bi_cd   }, { "jobs", bi_jobs },
    { "fg",   bi_fg   }, { "bg",   bi_bg   },
};

int builtin_is(const char *name)
{
    size_t i;

    for (i = 0; i < sizeof table / sizeof table[0]; i++)
        if (strcmp(name, table[i].name) == 0)
            return 1;
    return 0;
}

int builtin_run(int argc, char *argv[], int *st)
{
    size_t i;

    for (i = 0; i < sizeof table / sizeof table[0]; i++) {
        if (strcmp(argv[0], table[i].name) == 0) {
            *st = table[i].fn(argc, argv);
            return 1;
        }
    }
    return 0;
}
