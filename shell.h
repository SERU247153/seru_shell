#ifndef SHELL_H
#define SHELL_H

#define _POSIX_C_SOURCE 200809L

#include <signal.h>
#include <sys/wait.h>

#define MAX_LINE   256
#define MAX_COM    32
#define JOB_SLOTS  4
#define MAX_STAGE  8
#define CONF_FILE  ".myshell"

#define ST_EXIT(c)  (((c) & 0xff) << 8)

typedef struct {
    char *in;
    char *out;
    int   append;
} Redir;

typedef struct {
    char **argv;
    int    argc;
    Redir  rd;
} Stage;

typedef struct {
    Stage       st[MAX_STAGE];
    int         n;
    int         bg;
    const char *path;
} Cmd;

extern volatile sig_atomic_t g_intr;
extern int g_exit;

#endif
