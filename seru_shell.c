#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"

extern char **environ;

#define PROMPT	"seru> "

static void on_sigint(int signo)
{
	(void)signo;
	if (write(1, "\n" PROMPT, sizeof(PROMPT)) < 0)
		return;
}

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

static char *home_dir(void)
{
	char **e;

	for (e = environ; *e != NULL; e++)
		if (strncmp(*e, "HOME=", 5) == 0)
			return *e + 5;
	return "/";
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
	signal(SIGQUIT, SIG_IGN);

	while (1) {
		printf(PROMPT);
		fflush(stdout);
		signal(SIGINT, on_sigint);
		if (fgets(line, 255, stdin) == NULL) {
			printf("\n");
			break;
		}
		signal(SIGINT, SIG_IGN);
		if (strlen(line) == 254 && line[253] != '\n') {
			while (fgets(line, 255, stdin) != NULL && strlen(line) == 254 && line[253] != '\n')
				;
			fprintf(stderr, "seru_shell: line too long\n");
			continue;
		}

		if (split_line(line, com) == 0)
			continue;
		if (strcmp(com[0], "exit") == 0 || strcmp(com[0], "quit") == 0)
			break;
		if (strcmp(com[0], "cd") == 0) {
			if (com[1] == NULL)
				com[1] = home_dir();
			if (chdir(com[1]) != 0)
				perror("cd");
			continue;
		}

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
			signal(SIGINT, SIG_DFL);
			signal(SIGQUIT, SIG_DFL);
			execv(path_com, com);
			perror(path_com);
			_exit(127);
		}
		wait(&status);
		if (WIFSIGNALED(status))
			printf("\n");
	}
	return 0;
}
