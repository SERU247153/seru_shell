#include "shell.h"
#include "path.h"
#include "io.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#define MAX_PATH  16
#define DEF_PATH  "/bin:/usr/bin:/usr/local/bin"

static char        conf_path[PATH_MAX];
static struct stat seen;
static char        conf[1024];
static char       *pathPtr[MAX_PATH];

static char        path_com[sizeof conf + MAX_LINE];

static char *trim(char *s)
{
    char *e;

    s += strspn(s, " \t");
    e = s + strlen(s);
    while (e > s && strchr(" \t\r", e[-1]))
        *--e = '\0';
    while (e > s + 1 && e[-1] == '/')
        *--e = '\0';
    return s;
}

static void clear_paths(void)
{
    int i;

    for (i = 0; i < MAX_PATH; i++)
        pathPtr[i] = NULL;
}

static void split(char *v)
{
    char *save, *d;
    int   n = 0;

    clear_paths();
    d = strtok_r(v, ":", &save);
    for (; d != NULL; d = strtok_r(NULL, ":", &save)) {
        d = trim(d);
        if (*d != '\0' && n < MAX_PATH)
            pathPtr[n++] = d;
    }
}

static char *find_path(char *text)
{
    char *save, *ln, *p;

    ln = strtok_r(text, "\n", &save);
    for (; ln != NULL; ln = strtok_r(NULL, "\n", &save)) {
        p = ln + strspn(ln, " \t");
        if (strncmp(p, "PATH", 4) != 0)
            continue;
        p += 4 + strspn(p + 4, " \t");
        if (*p == '=')
            return p + 1;
    }
    return NULL;
}

static void load(void)
{
    char   *v = NULL;
    ssize_t n = -1;
    int     fd;

    memset(&seen, 0, sizeof seen);
    clear_paths();
    fd = open(conf_path, O_RDONLY);
    if (fd >= 0) {
        fstat(fd, &seen);
        do
            n = read(fd, conf, sizeof conf - 1);
        while (n < 0 && errno == EINTR);
        close(fd);
    }
    if (n > 0) {
        conf[n] = '\0';
        v = find_path(conf);
    }
    if (v != NULL)
        split(v);
    if (pathPtr[0] == NULL) {
        say(2, "seru_shell: no PATH in %s, using %s\n", CONF_FILE, DEF_PATH);
        strcpy(conf, DEF_PATH);
        split(conf);
    }
}

void path_init(void)
{
    char cwd[PATH_MAX - sizeof CONF_FILE - 1];

    if (getcwd(cwd, sizeof cwd) == NULL)
        strcpy(cwd, ".");
    snprintf(conf_path, sizeof conf_path, "%s/%s", cwd, CONF_FILE);
    load();
}

void path_refresh(void)
{
    struct stat st;

    if (stat(conf_path, &st) != 0)
        return;
    if (st.st_ino == seen.st_ino
        && st.st_size == seen.st_size
        && st.st_mtim.tv_sec == seen.st_mtim.tv_sec
        && st.st_mtim.tv_nsec == seen.st_mtim.tv_nsec)
        return;
    say(2, "seru_shell: %s changed, PATH reloaded\n", CONF_FILE);
    load();
}

const char *path_find(char *com[])
{
    int i, found;

    if (strchr(com[0], '/') != NULL)
        return com[0];
    path_refresh();

    found = 0;
    for (i = 0; i < MAX_PATH && pathPtr[i] != NULL; i++) {
        sprintf(path_com, "%s/%s", pathPtr[i], com[0]);
        if (access(path_com, F_OK) == 0) {
            found = 1;
            break;
        }
    }
    return found ? path_com : NULL;
}
