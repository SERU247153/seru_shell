#ifndef SHELL_H
#define SHELL_H

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <semaphore.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_LINE   256
#define MAX_COM    32
#define MAX_PATH   10
#define MAX_CMD    8
#define MAX_JOB    4
#define CONF_FILE  ".myshell"
#define DEF_PATH   "/bin:/usr/bin:/usr/local/bin"

typedef struct {
    char *argv[MAX_COM];
    int   argc;
    char *in_file;
    char *out_file;
    int   append;
    char  path[768];
} Command;

void path_init(void);
int  load_path(char *pathPtr[]);
int  find_command(char *pathPtr[], char *name, char *path_com);

int  tokenize(char *line, char *words[], int is_op[]);
int  make_commands(char *words[], int is_op[], int n, Command cmds[], int *bg);

int  run_commands(Command cmds[], int ncmd, int bg);

void job_init(void);
int  job_wait_slot(void);
void job_add(pid_t pids[], int npid, char *name);
void job_check(void);
void job_list(void);

#endif
