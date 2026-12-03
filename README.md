# seru_shell

`.myshell`의 PATH를 순차 탐색해 `access(2)`로 명령을 찾고 `fork → execv → waitpid`로 실행하는 미니 셸.
따옴표, 리다이렉션(`<` `>` `>>`), 파이프(`|`), 백그라운드(`&`, 세마포어로 최대 4개)를 지원하고 Ctrl-Z는 무시한다.

## 빌드와 실행

```bash
make            # gcc -std=c99 -O2 -Wall -Wextra -Werror
make test       # 자동 테스트
./seru_shell
make evidence   # 실행 환경·해시·strace 기록을 evidence/에 생성
```

필요: gcc, make, glibc 2.34 이상 (RHEL 9 / Fedora / Ubuntu 22.04+). x86_64 권장 — AArch64에는 `access` 시스템콜 번호가 없어 strace에 `faccessat`으로 보인다.

## 구조

| 파일 | 역할 | 시스템콜 |
|---|---|---|
| `seru_shell.c` | 입력 루프(`printf`·`fgets`), 내장 명령 `exit` `quit` `cd` `jobs` | `sigaction chdir` |
| `path.c` | 명령마다 `.myshell` 읽기, PATH 탐색 (슬라이드 4 코드 + `break`) | `getcwd open read close access` |
| `parse.c` | 한 줄 → 단어(따옴표 처리) → 명령 단위(`\|` `<` `>` `>>` `&`) | — |
| `exec.c` | `fork → execv → waitpid`, 파이프, 리다이렉션 | `pipe fork dup2 open close execve wait4` |
| `job.c` | 백그라운드 작업 표, 세마포어(빈 자리 4개) | `waitpid(WNOHANG)` + `sem_*` |
| `shell.h` | 상수와 `Command` 구조체 | — |

## 사용 예

```
seru> echo "a   b" > out.txt
seru> sort < out.txt | tr a-z A-Z
A   B
seru> sleep 30 &
[1] 4321
seru> jobs
[1]  Running	sleep (pid 4321)
slots: 3/4 free
```

## 개선 이력 (v1.0 → v1.1)

기준점 v1.0 = 커밋 `ecd693c` (과제 요구사항 충족본, 테스트 22종).
결함·미구현을 이슈로 기록하고, **기대 동작을 테스트로 먼저 고정해 CI가 실패함을 보인 뒤(❌)**, 수정 커밋으로 같은 테스트를 통과시켰다(✅).

| 이슈 | 내용 | 실패 테스트 → CI | 수정 → CI | PR |
|---|---|---|---|---|
| #1 | 프롬프트·에러 접두사를 `seru`로 | `81a9b69` [❌](https://github.com/SERU247153/seru_shell/actions/runs/47147858158) | `2ca86da` [✅](https://github.com/SERU247153/seru_shell/actions/runs/47148020929) | #7 |
| #2 | 따옴표 미지원 (bug) | `794e421` [❌](https://github.com/SERU247153/seru_shell/actions/runs/47148381853) | `743bb72` [✅](https://github.com/SERU247153/seru_shell/actions/runs/47148648789) | #8 |
| #3 | 리다이렉션 `<` `>` `>>` | `adeded8` [❌](https://github.com/SERU247153/seru_shell/actions/runs/47148963945) | `658cbd3` [✅](https://github.com/SERU247153/seru_shell/actions/runs/47149313328) | #9 |
| #4 | 파이프 `\|` | `9ef9aab` [❌](https://github.com/SERU247153/seru_shell/actions/runs/47149702282) | `62081d8` [✅](https://github.com/SERU247153/seru_shell/actions/runs/47150259791) | #10 |
| #5 | Ctrl-Z 시 셸 전체 정지 (bug) | `2d9598b` [❌](https://github.com/SERU247153/seru_shell/actions/runs/47150768043) | `9524976` [✅](https://github.com/SERU247153/seru_shell/actions/runs/47151395035) | #11 |
| #6 | `access(F_OK)`는 실행 불가 파일도 찾음 | — | 설계상 유지 (슬라이드 3·4 조건) | — |

테스트: 22종 → 52종.

### v1.2 — 학부 과정 수준으로 다시 작성

v1.1의 기능 중 과제와 강의 범위(Ch.2·4·5·6·9)로 설명할 수 있는 것만 남기고 코드를 단순하게 다시 썼다. 테스트 48종.

- 입출력은 슬라이드대로 `printf`·`fgets` (fork 전 출력 중복은 `setbuf(stdout, NULL)`로 방지)
- `.myshell`은 설계서 6번대로 명령마다 다시 읽는다 (변경 감지 서명 제거)
- 파이프는 셸이 단계마다 `pipe → fork → dup2` 후 전부 `waitpid` (runner 프로세스 제거)
- 백그라운드 회수는 SIGCHLD 핸들러 대신 프롬프트 직전 `waitpid(-1, WNOHANG)`
- Ctrl-Z는 셸과 자식 모두 무시 (`fg`·`bg` 제거)

### Notice.
- 끝난 백그라운드 작업은 다음 프롬프트 직전에 회수·보고된다 (그 전까지는 잠시 좀비로 남는다).
- Ctrl-Z(작업 정지)·`fg`·`bg`, 변수 확장(`$HOME`), `~`, 히스토리, `&&`·`;`는 지원하지 않는다.
- 파이프라인 안의 내장 명령은 PATH에서 찾는다 (`cd | cat` → Command not found).
