#define _XOPEN_SOURCE 700

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define JOB_SLOTS 4

static char shell[4096];
static int  passed, failed;

typedef struct { pid_t pid; int in, out; } Proc;

static void check(const char *name, int ok)
{
    printf("  %s  %s\n", ok ? "PASS" : "FAIL", name);
    ok ? passed++ : failed++;
}

static double now(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void msleep(int ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };

    nanosleep(&ts, NULL);
}

static Proc spawn(const char *dir)
{
    int  in[2], out[2];
    Proc p;

    if (pipe(in) < 0 || pipe(out) < 0) {
        perror("pipe");
        exit(2);
    }
    if ((p.pid = fork()) == 0) {
        setpgid(0, 0);
        if (chdir(dir) < 0)
            _exit(2);
        dup2(in[0], 0);
        dup2(out[1], 1);
        dup2(out[1], 2);
        close(in[0]); close(in[1]); close(out[0]); close(out[1]);
        execl(shell, "seru_shell", (char *)NULL);
        _exit(127);
    }
    setpgid(p.pid, p.pid);
    close(in[0]);
    close(out[1]);
    p.in = in[1];
    p.out = out[0];
    return p;
}

static void say(Proc *p, const char *s)
{
    if (write(p->in, s, strlen(s)) < 0)
        perror("write");
}

static char *finish(Proc *p, int *status)
{
    size_t  cap = 4096, len = 0;
    char   *buf = malloc(cap);
    ssize_t r;

    close(p->in);
    while ((r = read(p->out, buf + len, cap - len - 1)) > 0)
        if ((len += (size_t)r) + 1 >= cap)
            buf = realloc(buf, cap *= 2);
    buf[len] = '\0';
    close(p->out);
    waitpid(p->pid, status, 0);
    return buf;
}

static char *run(const char *dir, const char *script, int *status)
{
    Proc p = spawn(dir);

    say(&p, script);
    return finish(&p, status);
}

static int count(const char *hay, const char *needle)
{
    int n = 0;

    while ((hay = strstr(hay, needle)) != NULL) {
        n++;
        hay += strlen(needle);
    }
    return n;
}

static int zombies_of(pid_t parent)
{
    DIR           *d = opendir("/proc");
    struct dirent *e;
    char           path[300], buf[512], *rp, state;
    int            n = 0, fd, ppid;
    ssize_t        r;

    while (d && (e = readdir(d)) != NULL) {
        if (!isdigit((unsigned char)e->d_name[0]))
            continue;
        snprintf(path, sizeof path, "/proc/%s/stat", e->d_name);
        if ((fd = open(path, O_RDONLY)) < 0)
            continue;
        r = read(fd, buf, sizeof buf - 1);
        close(fd);
        if (r <= 0)
            continue;
        buf[r] = '\0';
        if ((rp = strrchr(buf, ')')) != NULL &&
            sscanf(rp + 1, " %c %d", &state, &ppid) == 2 && ppid == parent && state == 'Z')
            n++;
    }
    if (d)
        closedir(d);
    return n;
}

static int stat_of(pid_t pid, char *state, int *pgrp)
{
    char    path[64], buf[512], *rp;
    int     fd, ppid;
    ssize_t r;

    snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
    if ((fd = open(path, O_RDONLY)) < 0)
        return -1;
    r = read(fd, buf, sizeof buf - 1);
    close(fd);
    if (r <= 0)
        return -1;
    buf[r] = '\0';
    if ((rp = strrchr(buf, ')')) == NULL
        || sscanf(rp + 1, " %c %d %d", state, &ppid, pgrp) != 3)
        return -1;
    return 0;
}

static int live_in_group(pid_t pgid)
{
    DIR           *d = opendir("/proc");
    struct dirent *e;
    char           state;
    int            n = 0, pgrp;

    while (d && (e = readdir(d)) != NULL) {
        if (!isdigit((unsigned char)e->d_name[0]))
            continue;
        if (stat_of(atoi(e->d_name), &state, &pgrp) == 0 && pgrp == pgid && state != 'Z')
            n++;
    }
    if (d)
        closedir(d);
    return n;
}

static int ctrl_z_stops_shell(Proc *p)
{
    char state = '?';
    int  pgrp;

    kill(-p->pid, SIGTSTP);
    msleep(300);
    if (stat_of(p->pid, &state, &pgrp) != 0 || state != 'T')
        return 0;
    kill(-p->pid, SIGKILL);
    return 1;
}

static void write_file(const char *path, const char *text, mode_t mode)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, mode);

    if (fd < 0 || write(fd, text, strlen(text)) < 0) {
        perror(path);
        exit(2);
    }
    close(fd);
    chmod(path, mode);
}

int main(int argc, char *argv[])
{
    char   base[] = "/tmp/seru_test_XXXXXX", d1[64], d2[128], d3[64], f[400], conf[400];
    char  *out;
    int    st, i;
    double t;
    Proc   p;

    if (argc < 2 || realpath(argv[1], shell) == NULL) {
        fprintf(stderr, "usage: %s ./seru_shell\n", argv[0]);
        return 2;
    }
    if (mkdtemp(base) == NULL)
        return 2;

    snprintf(d1, sizeof d1, "%s/d1", base);
    snprintf(f, sizeof f, "%s/first", base);
    mkdir(d1, 0755);
    mkdir(f, 0755);
    snprintf(conf, sizeof conf, "# test\nPATH = %s/first/:/bin:/usr/bin:/usr/local/bin\n", base);
    snprintf(d2, sizeof d2, "%s/.myshell", d1);
    write_file(d2, conf, 0644);
    snprintf(d2, sizeof d2, "%s/first/date", base);
    write_file(d2, "#!/bin/sh\necho FAKE-DATE\n", 0755);
    snprintf(d2, sizeof d2, "%s/first/hello", base);
    write_file(d2, "#!/bin/sh\necho SHOULD-NOT-RUN\n", 0644);

    snprintf(d2, sizeof d2, "%s/d2", base);
    snprintf(d3, sizeof d3, "%s/d3", base);
    mkdir(d2, 0755);
    mkdir(d3, 0755);
    snprintf(f, sizeof f, "%s/.myshell", d2);
    write_file(f, "PATH=/bin:/usr/bin:/usr/local/bin\n", 0644);

    printf("[설계 5–11] .myshell · 순차 탐색\n");
    out = run(d1, "date\n", &st);
    check("PATH 앞쪽 경로가 우선 (break 가 없으면 마지막 경로로 덮어써짐)", strstr(out, "FAKE-DATE") != NULL);
    free(out);
    out = run(d1, "hello\n", &st);
    check("실행 권한 없는 파일: F_OK 로 찾음 → execv 거부, 종료 코드 126", strstr(out, "Permission denied") && WEXITSTATUS(st) == 126 && !strstr(out, "SHOULD-NOT-RUN"));
    free(out);
    out = run(d2, "nosuch\n", &st);
    check("없는 명령 → \"Command not found\" (슬라이드 4), 종료 코드 127", strstr(out, "seru> Command not found\n") && WEXITSTATUS(st) == 127);
    free(out);
    out = run(d3, "echo ok\n", &st);
    check(".myshell 없음 → 경고 후 기본 경로", strstr(out, "no PATH") && strstr(out, "ok"));
    free(out);

    printf("[설계 1–4] 루프 · 실행 · 종료\n");
    out = run(d2, "echo a b   c\n", &st);
    check("명령과 옵션 분리", strstr(out, "a b c\n") != NULL);
    free(out);
    out = run(d2, "false\n", &st);
    check("프롬프트는 항상 \"seru> \" (#1), 상태는 st 에 보관", count(out, "seru> ") == 2 && !strstr(out, "myshell") && !strstr(out, "[0x") && WEXITSTATUS(st) == 1);
    free(out);
    out = run(d2, "exit 7\necho never\n", &st);
    check("exit 7 → 셸 종료 코드 7", WIFEXITED(st) && WEXITSTATUS(st) == 7 && !strstr(out, "never"));
    free(out);
    out = run(d2, "quit\n", &st);
    check("quit → 종료 코드 0", WIFEXITED(st) && WEXITSTATUS(st) == 0);
    free(out);
    out = run(d2, "cd /\npwd\ncd /nonexist\n", &st);
    check("cd 는 셸 자신의 cwd 를 바꿈, 실패 시 \"cd: No such file or directory\" (슬라이드 5)", strstr(out, "> /\n") && strstr(out, "cd: No such file or directory\n"));
    free(out);
    memset(f, 'a', 300);
    f[300] = '\n';
    f[301] = '\0';
    out = run(d2, f, &st);
    check("256자 초과 입력은 실행하지 않음", strstr(out, "line too long") != NULL);
    check("에러 접두사는 실행 파일 이름 \"seru_shell: \" (#1)", strstr(out, "seru_shell: line too long\n") != NULL);
    free(out);

    printf("[센터] 세마포어 슬롯 (JOB_SLOTS=%d)\n", JOB_SLOTS);
    t = now();
    out = run(d2, "sleep 1 &\nsleep 1 &\nsleep 1 &\nsleep 1 &\nsleep 1 &\njobs\n", &st);
    t = now() - t;
    check("5번째 job 은 슬롯이 빌 때까지 대기", strstr(out, "all job slots busy") && t >= 0.9);
    check("대기 후 실행되어 [n] pid 출력 5회", count(out, "] ") - count(out, "]> ") >= 5);
    free(out);

    p = spawn(d2);
    for (i = 0; i < 200; i++)
        say(&p, "true &\n");
    say(&p, "sleep 0.5\n");
    msleep(1500);
    check("짧은 bg job 200개 후 좀비 0개", zombies_of(p.pid) == 0);
    say(&p, "jobs\n");
    out = finish(&p, &st);
    check("200개 모두 Done 보고", count(out, "Done") == 200);
    check("모든 슬롯 반환 (4/4 free)", strstr(out, "slots: 4/4 free") != NULL);
    free(out);

    printf("[시그널] Ctrl-C\n");
    p = spawn(d2);
    say(&p, "sleep 1 &\nsleep 5\n");
    msleep(400);
    t = now();
    kill(-p.pid, SIGINT);
    msleep(200);
    say(&p, "echo alive\njobs\n");
    out = finish(&p, &st);
    t = now() - t;
    check("포그라운드만 종료 (sleep 5 가 즉시 끝남), 셸 생존", strstr(out, "alive") && t < 2.5);
    check("백그라운드 job 은 Ctrl-C 무시 (Running)", strstr(out, "Running\tsleep") != NULL);
    free(out);

    p = spawn(d2);
    say(&p, "sleep 3 &\nsleep 3 &\nsleep 3 &\nsleep 3 &\nsleep 3 &\n");
    msleep(400);
    t = now();
    kill(-p.pid, SIGINT);
    msleep(200);
    say(&p, "echo after\n");
    out = finish(&p, &st);
    check("슬롯 대기는 Ctrl-C 로 취소 (5번째 job 은 시작 안 됨)", strstr(out, "after") && count(out, "] ") == 4);
    free(out);

    printf("[설계 6] 명령마다 .myshell 반영\n");
    snprintf(f, sizeof f, "%s/.myshell", d2);
    p = spawn(d2);
    say(&p, "date\nls /proc/self/fd\n");
    msleep(300);
    snprintf(conf, sizeof conf, "PATH=%s/first:/bin:/usr/bin:/usr/local/bin\n", base);
    write_file(f, conf, 0644);
    say(&p, "date\ncd /\ndate\n");
    out = finish(&p, &st);
    check("실행 중 수정 → 다음 명령부터 새 PATH", count(out, "FAKE-DATE") == 2);
    check("변경 감지 메시지는 1회만 (서명이 같으면 다시 읽지 않음)", count(out, "PATH reloaded") == 1);
    check("cd / 후에도 실행 디렉토리의 .myshell 사용", count(out, "FAKE-DATE") == 2);
    check("child 에 새는 fd 없음 (0 1 2 + ls 자신의 3)", strstr(out, "0\n1\n2\n3\nseru> ") != NULL);
    free(out);


    printf("[#2] 따옴표\n");
    out = run(d2, "echo \"a   b\"\n", &st);
    check("\"a   b\" → 공백 3칸 유지, 따옴표 제거", strstr(out, "> a   b\n") != NULL);
    free(out);
    out = run(d2, "echo 'x \"y\" z'\n", &st);
    check("작은따옴표 안의 큰따옴표는 글자", strstr(out, "> x \"y\" z\n") != NULL);
    free(out);
    out = run(d2, "echo a\"b c\"d\n", &st);
    check("단어 중간의 따옴표: a\"b c\"d → ab cd", strstr(out, "> ab cd\n") != NULL);
    free(out);
    out = run(d2, "echo \"&\"\n", &st);
    check("따옴표 안의 & 는 백그라운드 아님", strstr(out, "> &\n") && !strstr(out, "[1]"));
    free(out);
    out = run(d2, "echo \"oops\nexit 3\n", &st);
    check("닫히지 않은 따옴표 → syntax error, 실행 안 함", strstr(out, "unterminated quote") && !strstr(out, "oops") && WEXITSTATUS(st) == 3);
    free(out);


    printf("[#3] 리다이렉션 < > >>\n");
    out = run(d2, "echo hi > r1.txt\ncat r1.txt\n", &st);
    check("echo hi > r1.txt → 파일에 기록, 화면에는 안 나옴", count(out, "hi\n") == 1 && strstr(out, "> hi\n"));
    free(out);
    out = run(d2, "echo a > r2.txt\necho b >> r2.txt\ncat r2.txt\n", &st);
    check(">> 는 이어 쓰기 (a, b 순서)", strstr(out, "a\nb\n") != NULL);
    free(out);
    out = run(d2, "tr a-z A-Z < r1.txt\n", &st);
    check("< 로 표준 입력 연결 (hi → HI)", strstr(out, "HI\n") != NULL);
    free(out);
    out = run(d2, "echo x>r3.txt\ncat r3.txt\n", &st);
    check("공백 없는 x>r3.txt 도 연산자로 인식", strstr(out, "> x\n") != NULL);
    free(out);
    out = run(d2, "echo \"a > b\"\n", &st);
    check("따옴표 안의 > 는 글자 (#2 연계)", strstr(out, "> a > b\n") != NULL);
    free(out);
    out = run(d2, "echo >\nexit 4\n", &st);
    check("대상 파일 없는 > → syntax error", strstr(out, "syntax error") && WEXITSTATUS(st) == 4);
    free(out);
    out = run(d2, "cat < /nonexist/x\necho after\n", &st);
    check("열기 실패 → 해당 명령만 실패, 셸 생존", strstr(out, "seru_shell: /nonexist/x: No such file or directory") && strstr(out, "after"));
    free(out);


    printf("[#4] 파이프 |\n");
    out = run(d2, "echo \"b a c\" | tr ' ' '\\n' | sort\n", &st);
    check("3단 파이프: echo | tr | sort → a b c", strstr(out, "> a\nb\nc\n") != NULL);
    free(out);
    out = run(d2, "sort < r2.txt | tr a-z A-Z > r4.txt\ncat r4.txt\n", &st);
    check("리다이렉션과 혼용: sort < f | tr > g (#3 연계)", strstr(out, "> A\nB\n") != NULL);
    free(out);
    t = now();
    out = run(d2, "yes | head -1\n", &st);
    t = now() - t;
    check("yes | head -1 → 멈추지 않음 (쓰지 않는 끝을 모두 close, SIGPIPE)", strstr(out, "> y\n") && t < 2.0);
    free(out);
    out = run(d2, "ls /proc/self/fd | cat\n", &st);
    check("파이프 단계에 새는 fd 없음 (0 1 2 3)", strstr(out, "> 0\n1\n2\n3\nseru> ") != NULL);
    free(out);
    out = run(d2, "false | true\n", &st);
    check("종료 코드는 마지막 단계 (false | true → 0)", WIFEXITED(st) && WEXITSTATUS(st) == 0);
    free(out);
    out = run(d2, "true | false\n", &st);
    check("종료 코드는 마지막 단계 (true | false → 1)", WIFEXITED(st) && WEXITSTATUS(st) == 1);
    free(out);
    out = run(d2, "nosuch | cat\necho alive\n", &st);
    check("없는 명령이 섞여도 셸 생존, Command not found", strstr(out, "Command not found") && strstr(out, "alive"));
    free(out);
    out = run(d2, "| ls\nls |\necho \"a | b\"\n", &st);
    check("빈 단계 → syntax error, 따옴표 안의 | 는 글자", count(out, "syntax error") == 2 && strstr(out, "> a | b\n"));
    free(out);
    p = spawn(d2);
    say(&p, "sleep 0.3 | cat &\njobs\n");
    msleep(900);
    check("백그라운드 파이프라인 → 좀비 0개", zombies_of(p.pid) == 0);
    say(&p, "jobs\n");
    out = finish(&p, &st);
    check("백그라운드 파이프라인은 작업 1개로 관리, Done 1회", !strstr(out, "[2]") && count(out, "Done") == 1);
    free(out);


    printf("[#5] Ctrl-Z (SIGTSTP) · fg · bg\n");
    p = spawn(d2);
    say(&p, "sleep 1 &\nsleep 2\n");
    msleep(400);
    i = ctrl_z_stops_shell(&p);
    check("Ctrl-Z → 셸 자신은 정지하지 않음", !i);
    t = now();
    if (!i)
        say(&p, "jobs\nfg\necho resumed\n");
    out = finish(&p, &st);
    t = now() - t;
    check("포그라운드 작업만 정지 → \"[n]  Stopped\" 보고", !i && strstr(out, "Stopped\tsleep"));
    check("백그라운드 작업(&)은 Ctrl-Z 영향 없음 (Running)", !i && strstr(out, "Running\tsleep"));
    check("fg → 정지 작업을 이어서 끝까지 실행한 뒤 다음 명령", !i && strstr(out, "resumed") && t >= 1.0);
    free(out);

    p = spawn(d2);
    say(&p, "sleep 1 | cat\n");
    msleep(300);
    i = ctrl_z_stops_shell(&p);
    if (!i) {
        say(&p, "bg\n");
        msleep(1300);
        check("파이프라인 + bg → 좀비 0개", zombies_of(p.pid) == 0);
        say(&p, "jobs\n");
    }
    out = finish(&p, &st);
    check("파이프라인도 한 작업으로 정지, bg 로 재개 → Done", !i && strstr(out, "Stopped\tsleep") && count(out, "Done") == 1);
    free(out);

    p = spawn(d2);
    say(&p, "sleep 30\n");
    msleep(300);
    i = ctrl_z_stops_shell(&p);
    out = finish(&p, &st);
    msleep(300);
    check("셸 종료 시 정지 작업 정리 (고아 0개)", !i && live_in_group(p.pid) == 0);
    free(out);

    printf("\n%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
