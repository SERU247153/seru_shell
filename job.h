#ifndef JOB_H
#define JOB_H

void job_init(void);
int  job_bg(char *argv[], const char *path, const Redir *rd);
void job_report(void);
void job_list(void);

#endif
