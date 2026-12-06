#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "shell.h"

static char *path_value(char *buf)
{
	char *p = buf;

	while (*p != '\0') {
		while (*p == ' ' || *p == '\t')
			p++;
		if (strncmp(p, "PATH", 4) == 0) {
			p += 4;
			while (*p == ' ' || *p == '\t')
				p++;
			if (*p == '=')
				return p + 1;
		}
		while (*p != '\0' && *p != '\n')
			p++;
		if (*p == '\n')
			p++;
	}
	return NULL;
}

int read_path(char *conf, char *pathPtr[])
{
	static char buf[MAX_LINE];
	char *p;
	int fd, size, n;

	for (n = 0; n < MAX_PATH; n++)
		pathPtr[n] = NULL;
	fd = open(conf, O_RDONLY);
	if (fd < 0)
		return 0;
	size = read(fd, buf, sizeof(buf) - 1);
	close(fd);
	if (size <= 0)
		return 0;
	buf[size] = '\0';

	p = path_value(buf);
	n = 0;
	while (p != NULL && *p != '\0' && *p != '\n' && n < MAX_PATH) {
		if (*p == ':' || *p == ' ' || *p == '\t') {
			*p++ = '\0';
			continue;
		}
		pathPtr[n++] = p;
		while (*p != '\0' && *p != '\n' && *p != ':' && *p != ' ' && *p != '\t')
			p++;
		if (*p == '\n')
			*p = '\0';
	}
	return n;
}

int find_command(char *pathPtr[], char *com[], char *path_com)
{
	int i, found = 0;

	for (i = 0; i < MAX_PATH && pathPtr[i] != NULL; i++) {
		sprintf(path_com, "%s/%s", pathPtr[i], com[0]);
		if (access(path_com, F_OK) == 0) {
			found = 1;
			break;
		}
	}
	return found;
}
