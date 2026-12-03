#include "shell.h"

static char wbuf[MAX_LINE * 2];

int tokenize(char *line, char *words[], int is_op[])
{
    char *p = line;
    char *w = wbuf;
    char  quote;
    int   n = 0;

    while (1) {
        while (*p == ' ' || *p == '\t' || *p == '\n')
            p++;
        if (*p == '\0')
            break;
        if (n >= MAX_COM - 1) {
            fprintf(stderr, "seru_shell: too many arguments\n");
            return -1;
        }
        words[n] = w;

        if (*p == '|' || *p == '<' || *p == '&' || *p == '>') {
            *w++ = *p++;
            if (w[-1] == '>' && *p == '>')
                *w++ = *p++;
            *w++ = '\0';
            is_op[n++] = 1;
            continue;
        }

        quote = 0;
        while (*p != '\0') {
            if (quote != 0) {
                if (*p == quote)
                    quote = 0;
                else
                    *w++ = *p;
            } else if (*p == '"' || *p == '\'') {
                quote = *p;
            } else if (strchr(" \t\n|<>&", *p) != NULL) {
                break;
            } else {
                *w++ = *p;
            }
            p++;
        }
        if (quote != 0) {
            fprintf(stderr, "seru_shell: syntax error: unterminated quote\n");
            return -1;
        }
        *w++ = '\0';
        is_op[n++] = 0;
    }
    words[n] = NULL;
    return n;
}

static int syntax_error(const char *near)
{
    fprintf(stderr, "seru_shell: syntax error near '%s'\n", near);
    return -1;
}

int make_commands(char *words[], int is_op[], int n, Command cmds[], int *bg)
{
    Command *c;
    int      i, k = 0;

    *bg = 0;
    if (n > 0 && is_op[n - 1] && strcmp(words[n - 1], "&") == 0) {
        *bg = 1;
        n--;
    }
    if (n == 0)
        return 0;

    c = &cmds[0];
    memset(c, 0, sizeof(Command));
    for (i = 0; i < n; i++) {
        if (!is_op[i]) {
            c->argv[c->argc++] = words[i];
            continue;
        }
        if (strcmp(words[i], "|") == 0) {
            if (c->argc == 0)
                return syntax_error("|");
            k++;
            if (k == MAX_CMD) {
                fprintf(stderr, "seru_shell: too many commands\n");
                return -1;
            }
            c = &cmds[k];
            memset(c, 0, sizeof(Command));
            continue;
        }
        if (strcmp(words[i], "&") == 0)
            return syntax_error("&");

        if (i + 1 >= n || is_op[i + 1])
            return syntax_error(words[i]);
        if (strcmp(words[i], "<") == 0) {
            c->in_file = words[++i];
        } else {
            c->append = (strcmp(words[i], ">>") == 0);
            c->out_file = words[++i];
        }
    }
    if (c->argc == 0)
        return syntax_error(k > 0 ? "|" : "newline");
    return k + 1;
}
