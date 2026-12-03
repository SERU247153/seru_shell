#ifndef EXEC_H
#define EXEC_H

#include "shell.h"

void exec_child(char *argv[], const char *path, const Redir *rd);
void run_child(const Cmd *c);
int  exec_fg(const Cmd *c);

#endif
