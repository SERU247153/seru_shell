#ifndef BUILTIN_H
#define BUILTIN_H

int builtin_is(const char *name);

int builtin_run(int argc, char *argv[], int *st);

#endif
