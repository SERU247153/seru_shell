#include "shell.h"

static char conf_path[512];
static char conf[512];
static char last[512];

void path_init(void)
{
    char cwd[256];

    if (getcwd(cwd, sizeof(cwd)) == NULL)
        strcpy(cwd, ".");
    snprintf(conf_path, sizeof(conf_path), "%s/%s", cwd, CONF_FILE);
}

static char *trim(char *s)
{
    int len;

    while (*s == ' ' || *s == '\t')
        s++;
    len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t'))
        s[--len] = '\0';
    while (len > 1 && s[len - 1] == '/')
        s[--len] = '\0';
    return s;
}

int load_path(char *pathPtr[])
{
    FILE *fp;
    char  buf[512];
    char *p, *dir;
    int   n, found = 0;

    fp = fopen(conf_path, "r");
    if (fp != NULL) {
        while (fgets(buf, sizeof(buf), fp) != NULL) {
            p = buf;
            while (*p == ' ' || *p == '\t')
                p++;
            if (strncmp(p, "PATH", 4) != 0)
                continue;
            p += 4;
            while (*p == ' ' || *p == '\t')
                p++;
            if (*p != '=')
                continue;
            p++;
            p[strcspn(p, "\r\n")] = '\0';
            strcpy(conf, p);
            found = 1;
            break;
        }
        fclose(fp);
    }
    if (!found)
        strcpy(conf, DEF_PATH);

    if (strcmp(conf, last) != 0) {
        if (!found)
            fprintf(stderr, "seru_shell: no PATH in %s, using %s\n", CONF_FILE, DEF_PATH);
        else if (last[0] != '\0')
            fprintf(stderr, "seru_shell: %s changed, PATH reloaded\n", CONF_FILE);
        strcpy(last, conf);
    }

    for (n = 0; n < MAX_PATH; n++)
        pathPtr[n] = NULL;
    n = 0;
    dir = strtok(conf, ":");
    while (dir != NULL && n < MAX_PATH) {
        dir = trim(dir);
        if (*dir != '\0')
            pathPtr[n++] = dir;
        dir = strtok(NULL, ":");
    }
    return n;
}

int find_command(char *pathPtr[], char *name, char *path_com)
{
    int i, found = 0;

    if (strchr(name, '/') != NULL) {
        strcpy(path_com, name);
        return 1;
    }
    for (i = 0; i < MAX_PATH && pathPtr[i] != NULL; i++) {
        sprintf(path_com, "%s/%s", pathPtr[i], name);
        if (access(path_com, F_OK) == 0) {
            found = 1;
            break;
        }
    }
    return found;
}
