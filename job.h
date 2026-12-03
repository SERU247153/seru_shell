#ifndef JOB_H
#define JOB_H

#include "shell.h"

void job_init(void);
int  job_bg(const Cmd *c);
void job_report(void);
void job_list(void);

#endif
