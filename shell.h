#ifndef SHELL_H
#define SHELL_H

#define MAX_LINE	256
#define MAX_COM		32
#define MAX_PATH	10
#define PATH_LEN	512
#define CONF_FILE	".myshell"

int read_path(char *conf, char *pathPtr[]);
int find_command(char *pathPtr[], char *com[], char *path_com);

#endif
