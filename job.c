#include "shell.h"
#include "job.h"
#include "exec.h"
#include "io.h"

#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <string.h>
#include <unistd.h>

static sem_t slots;

static volatile sig_atomic_t pid_of[JOB_SLOTS];
static volatile sig_atomic_t done[JOB_SLOTS];
static int  status_of[JOB_SLOTS];
static char name_of[JOB_SLOTS][32];
static int  armed;

static void on_chld(int sig)
{
    int e = errno, i, st;

    (void)sig;
    for (i = 0; i < JOB_SLOTS; i++) {
        if (pid_of[i] == 0 || done[i])
            continue;
        if (waitpid(pid_of[i], &st, WNOHANG) != pid_of[i])
            continue;
        status_of[i] = st;
        done[i] = 1;
        sem_post(&slots);
    }
    errno = e;
}

static void arm(int on)
{
    struct sigaction sa;

    if (armed == on)
        return;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on ? on_chld : SIG_DFL;
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGCHLD, &sa, NULL);
    armed = on;
}

void job_init(void)
{
    sem_init(&slots, 0, JOB_SLOTS);
}

static int take_slot(void)
{
    if (sem_trywait(&slots) == 0)
        return 0;
    say(2, "seru_shell: all job slots busy, waiting (Ctrl-C to cancel)\n");
    g_intr = 0;
    while (sem_wait(&slots) < 0) {
        if (errno != EINTR || g_intr)
            return -1;
    }
    return 0;
}

static void bg_child(char *argv[], const char *path, const Redir *rd,
                     sigset_t *old)
{
    int fd;

    sigprocmask(SIG_SETMASK, old, NULL);
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);
    fd = open("/dev/null", O_RDONLY);
    if (fd >= 0) {
        dup2(fd, 0);
        close(fd);
    }
    exec_child(argv, path, rd);
}

int job_bg(char *argv[], const char *path, const Redir *rd)
{
    sigset_t blk, old;
    pid_t    pid;
    int      i;

    if (take_slot() < 0)
        return ST_EXIT(1);

    sigemptyset(&blk);
    sigaddset(&blk, SIGCHLD);
    sigprocmask(SIG_BLOCK, &blk, &old);

    job_report();
    arm(1);
    for (i = 0; pid_of[i] != 0; i++)
        ;

    pid = fork();
    if (pid == 0)
        bg_child(argv, path, rd, &old);
    if (pid > 0) {
        pid_of[i] = pid;
        strncpy(name_of[i], argv[0], sizeof name_of[i] - 1);
        say(1, "[%d] %d\n", i + 1, (int)pid);
    } else {
        say(2, "seru_shell: fork: %s\n", strerror(errno));
        sem_post(&slots);
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return pid > 0 ? 0 : ST_EXIT(1);
}

void job_report(void)
{
    int i, st, alive = 0;

    for (i = 0; i < JOB_SLOTS; i++) {
        if (pid_of[i] == 0)
            continue;
        if (!done[i]) {
            alive++;
            continue;
        }
        st = status_of[i];
        if (st == 0)
            say(1, "[%d]  Done\t%s\n", i + 1, name_of[i]);
        else
            say(1, "[%d]  Exit 0x%04x\t%s\n", i + 1, st, name_of[i]);
        pid_of[i] = 0;
        done[i] = 0;
    }
    if (alive == 0)
        arm(0);
}

void job_list(void)
{
    int i, used = 0;

    job_report();
    for (i = 0; i < JOB_SLOTS; i++) {
        if (pid_of[i] == 0)
            continue;
        used++;
        say(1, "[%d]  Running\t%s (pid %d)\n",
            i + 1, name_of[i], (int)pid_of[i]);
    }
    say(1, "slots: %d/%d free\n", JOB_SLOTS - used, JOB_SLOTS);
}
