#include "shell.h"

typedef struct {
    int   used;
    pid_t pids[MAX_CMD];
    int   npid;
    int   left;
    int   status;
    char  name[32];
} Job;

static Job   jobs[MAX_JOB];
static sem_t slots;

void job_init(void)
{
    sem_init(&slots, 0, MAX_JOB);
}

static void finish(pid_t pid, int status)
{
    int i, j;

    for (i = 0; i < MAX_JOB; i++) {
        if (!jobs[i].used)
            continue;
        for (j = 0; j < jobs[i].npid; j++) {
            if (jobs[i].pids[j] != pid)
                continue;
            jobs[i].pids[j] = 0;
            if (j == jobs[i].npid - 1)
                jobs[i].status = status;
            jobs[i].left--;
            if (jobs[i].left == 0)
                sem_post(&slots);
            return;
        }
    }
}

int job_wait_slot(void)
{
    pid_t pid;
    int   status;

    if (sem_trywait(&slots) == 0)
        return 0;
    fprintf(stderr, "seru_shell: all job slots busy, waiting (Ctrl-C to cancel)\n");
    while (sem_trywait(&slots) != 0) {
        pid = waitpid(-1, &status, 0);
        if (pid < 0)
            return -1;
        finish(pid, status);
    }
    return 0;
}

static void report(void)
{
    int i;

    for (i = 0; i < MAX_JOB; i++) {
        if (!jobs[i].used || jobs[i].left > 0)
            continue;
        if (jobs[i].status == 0)
            printf("[%d]  Done\t%s\n", i + 1, jobs[i].name);
        else
            printf("[%d]  Exit 0x%04x\t%s\n", i + 1, jobs[i].status, jobs[i].name);
        jobs[i].used = 0;
    }
}

void job_check(void)
{
    pid_t pid;
    int   status;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
        finish(pid, status);
    report();
}

void job_add(pid_t pids[], int npid, char *name)
{
    int i, j;

    report();
    for (i = 0; i < MAX_JOB; i++)
        if (!jobs[i].used)
            break;
    if (i == MAX_JOB)
        return;

    jobs[i].used = 1;
    jobs[i].npid = npid;
    jobs[i].left = npid;
    jobs[i].status = 0;
    for (j = 0; j < npid; j++)
        jobs[i].pids[j] = pids[j];
    strncpy(jobs[i].name, name, sizeof(jobs[i].name) - 1);
    jobs[i].name[sizeof(jobs[i].name) - 1] = '\0';
    printf("[%d] %d\n", i + 1, (int)pids[npid - 1]);
}

void job_list(void)
{
    int i, j, free_slots;

    job_check();
    for (i = 0; i < MAX_JOB; i++) {
        if (!jobs[i].used)
            continue;
        for (j = 0; j < jobs[i].npid && jobs[i].pids[j] == 0; j++)
            ;
        printf("[%d]  Running\t%s (pid %d)\n", i + 1, jobs[i].name, (int)jobs[i].pids[j]);
    }
    sem_getvalue(&slots, &free_slots);
    printf("slots: %d/%d free\n", free_slots, MAX_JOB);
}
