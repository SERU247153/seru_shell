#ifndef SHELL_H
#define SHELL_H

#define MAX_LINE	256
#define MAX_COM		32
#define MAX_PATH	10
#define MAX_CMD		8
#define PATH_LEN	512
#define CONF_FILE	".myshell"

typedef struct {
	char **argv;
	char path[PATH_LEN];
	char *in;
	char *out;
} Command;

typedef struct {
	int shmid;
	int semid;
	int *failed;
} Ipc;

int read_path(char *conf, char *pathPtr[]);
int find_command(char *pathPtr[], char *com[], char *path_com);

extern char OP_PIPE[], OP_IN[], OP_OUT[];
int split_pipe(char *com[], Command cmds[]);
void run_pipeline(Command cmds[], int ncmd, char *pathPtr[], Ipc *ipc);

int ipc_init(Ipc *ipc);
void ipc_cleanup(Ipc *ipc);
void ipc_fail(Ipc *ipc);

#endif
