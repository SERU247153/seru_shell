#ifndef EXEC_H
#define EXEC_H

#include "shell.h"

#include <sys/types.h>

void exec_child(char *argv[], const char *path, const Redir *rd);
void run_child(const Cmd *c);
int  exec_fg(const Cmd *c);
int  wait_fg(pid_t pid, const char *name);

#endif
