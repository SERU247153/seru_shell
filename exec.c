#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"

char OP_PIPE[] = "|", OP_IN[] = "<", OP_OUT[] = ">";

static int take_redirect(Command *c, char **p)
{
	char **q;

	if (p[1] == NULL || p[1] == OP_PIPE || p[1] == OP_IN || p[1] == OP_OUT)
		return 0;
	if (*p == OP_IN)
		c->in = p[1];
	else
		c->out = p[1];
	for (q = p; (*q = q[2]) != NULL; q++)
		;
	return 1;
}

int split_pipe(char *com[], Command cmds[])
{
	Command *c = cmds;
	char **p = com;

	c->argv = com;
	c->in = c->out = NULL;
	while (*p != NULL) {
		if (*p == OP_IN || *p == OP_OUT) {
			if (!take_redirect(c, p))
				break;
			continue;
		}
		if (*p == OP_PIPE) {
			if (p == c->argv)
				break;
			if (++c == cmds + MAX_CMD) {
				fprintf(stderr, "seru_shell: too many commands\n");
				return 0;
			}
			*p = NULL;
			c->argv = p + 1;
			c->in = c->out = NULL;
		}
		p++;
	}
	if (*p != NULL || c->argv[0] == NULL) {
		fprintf(stderr, "seru_shell: syntax error\n");
		return 0;
	}
	return c - cmds + 1;
}

static void move_fd(int from, int to)
{
	if (dup2(from, to) < 0) {
		perror("seru_shell: dup2");
		_exit(1);
	}
	close(from);
}

static void run_child(Command *c, int prevfd, int pip[2], Ipc *ipc)
{
	int fd;

	signal(SIGINT, SIG_DFL);
	signal(SIGQUIT, SIG_DFL);
	if (prevfd >= 0)
		move_fd(prevfd, 0);
	if (pip[1] >= 0) {
		close(pip[0]);
		move_fd(pip[1], 1);
	}
	if (c->in != NULL) {
		fd = open(c->in, O_RDONLY);
		if (fd < 0) {
			perror(c->in);
			_exit(1);
		}
		move_fd(fd, 0);
	}
	if (c->out != NULL) {
		fd = open(c->out, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) {
			perror(c->out);
			_exit(1);
		}
		move_fd(fd, 1);
	}
	execv(c->path, c->argv);
	perror(c->path);
	ipc_fail(ipc);
	_exit(127);
}

static int fork_all(Command cmds[], int ncmd, Ipc *ipc)
{
	Command *c, *last = cmds + ncmd - 1;
	int pip[2], prevfd = -1;
	pid_t pid;

	for (c = cmds; c <= last; c++) {
		pip[0] = pip[1] = -1;
		if (c < last && pipe(pip) < 0) {
			perror("seru_shell: pipe");
			break;
		}
		pid = fork();
		if (pid < 0) {
			perror("seru_shell: fork");
			if (pip[0] >= 0) {
				close(pip[0]);
				close(pip[1]);
			}
			break;
		}
		if (pid == 0)
			run_child(c, prevfd, pip, ipc);

		if (prevfd >= 0)
			close(prevfd);
		if (pip[1] >= 0)
			close(pip[1]);
		prevfd = pip[0];
	}
	if (prevfd >= 0)
		close(prevfd);
	return c - cmds;
}

void run_pipeline(Command cmds[], int ncmd, char *pathPtr[], Ipc *ipc)
{
	Command *c;
	int n, status, killed = 0;

	for (c = cmds; c < cmds + ncmd; c++) {
		if (!find_command(pathPtr, c->argv, c->path)) {
			printf("command not found\n");
			return;
		}
	}
	*ipc->failed = 0;
	n = fork_all(cmds, ncmd, ipc);
	while (n-- > 0) {
		wait(&status);
		if (WIFSIGNALED(status))
			killed = 1;
	}
	if (killed)
		printf("\n");

	n = *ipc->failed;
	if (ncmd > 1 && n > 0)
		fprintf(stderr, "seru_shell: pipeline: %d of %d commands failed to start\n", n, ncmd);
}
