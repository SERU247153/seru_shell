#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include "shell.h"

extern char **environ;

#define PROMPT	"seru> "

static void on_sigint(int signo)
{
	(void)signo;
	if (write(1, "\n" PROMPT, sizeof(PROMPT)) < 0)
		return;
}

static char *op_token(char c)
{
	if (c == '|')
		return OP_PIPE;
	if (c == '<')
		return OP_IN;
	if (c == '>')
		return OP_OUT;
	return NULL;
}

static char *close_quote(char *p)
{
	char quote = *p++;

	while (*p != '\0' && *p != quote)
		p++;
	if (*p == '\0') {
		fprintf(stderr, "seru_shell: unmatched quote\n");
		return NULL;
	}
	*p = '\0';
	return p + 1;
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
		if (op_token(*p) != NULL) {
			com[n++] = op_token(*p);
			*p++ = '\0';
			continue;
		}
		if (*p == '"' || *p == '\'') {
			com[n++] = p + 1;
			p = close_quote(p);
			if (p == NULL)
				return 0;
			continue;
		}
		com[n++] = p;
		while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\n' && op_token(*p) == NULL)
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
	char conf[PATH_LEN];
	Command cmds[MAX_CMD];
	Ipc ipc;
	int ncmd;

	if (getcwd(cwd, sizeof(cwd)) == NULL) {
		perror("seru_shell: getcwd");
		return 1;
	}
	sprintf(conf, "%s/%s", cwd, CONF_FILE);
	if (ipc_init(&ipc) < 0)
		return 1;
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
		ncmd = split_pipe(com, cmds);
		if (ncmd > 0)
			run_pipeline(cmds, ncmd, pathPtr, &ipc);
	}
	ipc_cleanup(&ipc);
	return 0;
}
