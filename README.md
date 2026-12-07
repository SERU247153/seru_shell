# seru_shell

시스템 프로그래밍 과제 myshell 구현 (국립한밭대학교 정보통신공학과)

## 설치와 실행

```bash
git clone https://github.com/SERU247153/seru_shell.git
cd seru_shell
make
./myshell
```

- 확인 환경: Red Hat Enterprise Linux 9, gcc, GNU make
- `./myshell` 과 `./seru_shell` 은 같은 프로그램입니다 (`make` 가 링크를 만듭니다).

## Troubleshooting

권한 문제로 인한 문제는 아래와 같은 내용으로 해결할 수 있습니다.

```bash
[rocky@test seru_shell]$ sudo chown -R rocky:rocky .

[rocky@test seru_shell]$ make
gcc -std=c99 -D_XOPEN_SOURCE=700 -D_DEFAULT_SOURCE -Wall -Wextra -Werror -O2 -o seru_shell seru_shell.c path.c exec.c ipc.c
ln -sf seru_shell myshell

[rocky@test seru_shell]$ ./myshell

```

## example

```
seru> date
seru> ls -l | wc -l
seru> echo hi > out.txt
seru> cat < out.txt
seru> nosuch
command not found
seru> exit
```

## .myshell

실행한 디렉토리의 `.myshell` 에서 PATH 를 읽습니다. 명령마다 다시 읽으므로 실행 중에 고쳐도 다음 명령부터 반영됩니다.

```
PATH = /bin:/usr/bin:/usr/local/bin
```

## 파일 구성

| 파일 | 역할 |
|---|---|
| `seru_shell.c` | 입력 루프, 단어 나누기, exit · quit · cd, 시그널 |
| `path.c` | `.myshell` 읽기, PATH 순서대로 명령 찾기 |
| `exec.c` | 파이프 · 리다이렉션, fork · execv · wait |
| `ipc.c` | 공유 메모리 · 세마포어로 파이프 자식의 실행 실패 수 집계 |
| `shell.h` | 상수, 구조체, 함수 선언 |

## 요구사항 대응

| 요구사항 | 구현 위치 |
|---|---|
| 1 무한 loop 로 명령 입력 | `main()` 의 `while (1)` + `fgets()` |
| 2 · 3 child 실행, parent 대기 | `fork_all()` · `run_child()` 의 `execv()`, `run_pipeline()` 의 `wait()` |
| 4 exit · quit 종료 | `main()` |
| 5 · 6 · 8 · 11 .myshell 의 PATH | `main()` 의 `getcwd()`, `read_path()` |
| 7 · 9 경로 순서대로 탐색 | `find_command()` |
| 10 command not found | `run_pipeline()` |
| 12 자료구조 · 시스템 콜 | `com[]` · `pathPtr[]` 주소 배열, `Command`, pipe · dup2 · signal · shm · sem |

## 정리

```bash
make clean
```
