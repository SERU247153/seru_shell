#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"

#define PROMPT	"seru> "

static int split_line(char *line, char *com[])
{
	char *p = line;
	int n = 0;

	while (*p != '\0') {
		if (*p == ' ' || *p == '\t' || *p == '\n') {
			*p++ = '\0';
			continue;
		}
		if (n == MAX_COM - 1) {
			fprintf(stderr, "seru_shell: too many arguments\n");
			return 0;
		}
		com[n++] = p;
		while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\n')
			p++;
	}
	com[n] = NULL;
	return n;
}

int main(void)
{
	char line[MAX_LINE], cwd[MAX_LINE], *pathPtr[MAX_PATH], *com[MAX_COM];
	char conf[PATH_LEN], path_com[PATH_LEN];
	pid_t pid;
	int status;

	if (getcwd(cwd, sizeof(cwd)) == NULL) {
		perror("seru_shell: getcwd");
		return 1;
	}
	sprintf(conf, "%s/%s", cwd, CONF_FILE);

	while (1) {
		printf(PROMPT);
		fflush(stdout);
		if (fgets(line, 255, stdin) == NULL) {
			printf("\n");
			break;
		}
		if (split_line(line, com) == 0)
			continue;
		if (strcmp(com[0], "exit") == 0 || strcmp(com[0], "quit") == 0)
			break;

		read_path(conf, pathPtr);
		if (!find_command(pathPtr, com, path_com)) {
			printf("command not found\n");
			continue;
		}
		pid = fork();
		if (pid < 0) {
			perror("fork");
			continue;
		}
		if (pid == 0) {
			execv(path_com, com);
			perror(path_com);
			_exit(127);
		}
		wait(&status);
	}
	return 0;
}
