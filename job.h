#ifndef JOB_H
#define JOB_H

#include "shell.h"

#include <sys/types.h>

void job_init(void);
int  job_bg(const Cmd *c);
int  job_stop(pid_t pid, const char *name);
int  job_fg(int argc, char *argv[]);
int  job_bg_resume(int argc, char *argv[]);
void job_report(void);
void job_list(void);
void job_cleanup(void);

#endif
