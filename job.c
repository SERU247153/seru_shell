#include "shell.h"
#include "job.h"
#include "exec.h"
#include "io.h"

#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static sem_t slots;

static volatile sig_atomic_t pid_of[JOB_SLOTS];
static volatile sig_atomic_t done[JOB_SLOTS];
static int           status_of[JOB_SLOTS];
static int           stopped[JOB_SLOTS];
static unsigned long seq_of[JOB_SLOTS], seq_next;
static char          name_of[JOB_SLOTS][32];
static int           armed;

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

static void block_chld(sigset_t *old)
{
    sigset_t blk;

    sigemptyset(&blk);
    sigaddset(&blk, SIGCHLD);
    sigprocmask(SIG_BLOCK, &blk, old);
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

static int add(pid_t pid, const char *name, int is_stopped)
{
    int i;

    for (i = 0; pid_of[i] != 0; i++)
        ;
    strncpy(name_of[i], name, sizeof name_of[i] - 1);
    name_of[i][sizeof name_of[i] - 1] = '\0';
    stopped[i] = is_stopped;
    seq_of[i] = ++seq_next;
    done[i] = 0;
    pid_of[i] = pid;
    arm(1);
    return i;
}

static void bg_child(const Cmd *c, sigset_t *old)
{
    int fd;

    sigprocmask(SIG_SETMASK, old, NULL);
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    fd = open("/dev/null", O_RDONLY);
    if (fd >= 0) {
        dup2(fd, 0);
        close(fd);
    }
    run_child(c);
}

int job_bg(const Cmd *c)
{
    sigset_t old;
    pid_t    pid;
    int      i;

    if (take_slot() < 0)
        return ST_EXIT(1);

    block_chld(&old);
    job_report();

    pid = fork();
    if (pid == 0)
        bg_child(c, &old);
    if (pid > 0) {
        i = add(pid, c->st[0].argv[0], 0);
        say(1, "[%d] %d\n", i + 1, (int)pid);
    } else {
        say(2, "seru_shell: fork: %s\n", strerror(errno));
        sem_post(&slots);
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return pid > 0 ? 0 : ST_EXIT(1);
}

int job_stop(pid_t pid, const char *name)
{
    sigset_t old;
    int      i;

    if (sem_trywait(&slots) < 0) {
        say(2, "\nseru_shell: no free job slot, resuming %s\n", name);
        return -1;
    }
    block_chld(&old);
    i = add(pid, name, 1);
    sigprocmask(SIG_SETMASK, &old, NULL);
    say(1, "\n[%d]  Stopped\t%s\n", i + 1, name);
    return 0;
}

static int pick(int argc, char *argv[], const char *who)
{
    int i, best = -1;

    if (argc > 1) {
        i = atoi(argv[1][0] == '%' ? argv[1] + 1 : argv[1]) - 1;
        if (i >= 0 && i < JOB_SLOTS && pid_of[i] != 0 && !done[i])
            return i;
        say(2, "seru_shell: %s: %s: no such job\n", who, argv[1]);
        return -1;
    }
    for (i = 0; i < JOB_SLOTS; i++)
        if (pid_of[i] != 0 && !done[i]
            && (best < 0 || seq_of[i] > seq_of[best]))
            best = i;
    if (best < 0)
        say(2, "seru_shell: %s: no current job\n", who);
    return best;
}

int job_fg(int argc, char *argv[])
{
    sigset_t old;
    pid_t    pid;
    char     name[sizeof name_of[0]];
    int      i;

    block_chld(&old);
    i = pick(argc, argv, "fg");
    if (i < 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        return ST_EXIT(1);
    }
    pid = pid_of[i];
    memcpy(name, name_of[i], sizeof name);
    pid_of[i] = 0;
    stopped[i] = 0;
    sem_post(&slots);
    sigprocmask(SIG_SETMASK, &old, NULL);

    say(1, "%s\n", name);
    kill(pid, SIGCONT);
    return wait_fg(pid, name);
}

int job_bg_resume(int argc, char *argv[])
{
    sigset_t old;
    int      i;

    block_chld(&old);
    i = pick(argc, argv, "bg");
    if (i >= 0 && !stopped[i]) {
        say(2, "seru_shell: bg: job %d already in background\n", i + 1);
        i = -1;
    }
    if (i >= 0) {
        stopped[i] = 0;
        kill(pid_of[i], SIGCONT);
        say(1, "[%d]  %s &\n", i + 1, name_of[i]);
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return i < 0 ? ST_EXIT(1) : 0;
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
        stopped[i] = 0;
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
        say(1, "[%d]  %s\t%s (pid %d)\n", i + 1,
            stopped[i] ? "Stopped" : "Running", name_of[i], (int)pid_of[i]);
    }
    say(1, "slots: %d/%d free\n", JOB_SLOTS - used, JOB_SLOTS);
}

void job_cleanup(void)
{
    int i, n = 0;

    for (i = 0; i < JOB_SLOTS; i++) {
        if (pid_of[i] == 0 || done[i] || !stopped[i])
            continue;
        kill(pid_of[i], SIGTERM);
        kill(pid_of[i], SIGCONT);
        n++;
    }
    if (n > 0)
        say(2, "seru_shell: terminated %d stopped job(s)\n", n);
}
