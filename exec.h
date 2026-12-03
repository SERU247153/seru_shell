#ifndef EXEC_H
#define EXEC_H

int  exec_fg(char *argv[], const char *path, const Redir *rd);
void exec_child(char *argv[], const char *path, const Redir *rd);

#endif
