# seru_shell

`.myshell`의 PATH를 순차 탐색해 `access(2)`로 명령을 찾고 `fork → execv → waitpid`로 실행하는 미니 셸.
따옴표, 리다이렉션(`<` `>` `>>`), 파이프(`|`), 백그라운드(`&`)와 Ctrl-Z·`fg`·`bg`를 지원한다.
시스템 프로그래밍 과제 (한밭대학교 정보통신공학과, 2026).

## 빌드와 실행

```bash
make            # gcc -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror
make test       # 자동 테스트
./seru_shell
make evidence   # 실행 환경·해시·strace 기록을 evidence/에 생성
```

필요: gcc, make, glibc 2.34 이상 (RHEL 9 / Fedora / Ubuntu 22.04+). x86_64 권장 — AArch64에는 `access` 시스템콜 번호가 없어 strace에 `faccessat`으로 보인다.

## 구조

| 파일 | 역할 | 시스템콜 |
|---|---|---|
| `seru_shell.c` | 입력 루프, 토큰 분리(따옴표·연산자), 파이프라인 단계 분할 | `sigaction` |
| `path.c` | `.myshell` 적재·재적재, PATH 탐색 | `getcwd open fstat read close stat access` |
| `exec.c` | 포그라운드 실행, 리다이렉션, 정지 감지 | `fork open dup2 execv waitpid(WUNTRACED) _exit` |
| `pipe.c` | 파이프라인 runner | `pipe fork dup2 close waitpid kill` |
| `builtin.c` | `exit` `quit` `cd` `jobs` `fg` `bg` | `chdir` |
| `job.c` | 작업 표 (세마포어 슬롯 4개), 백그라운드·정지 작업 | `sigprocmask fork waitpid kill` |
| `io.c` | 버퍼 없는 입출력 | `read write` |

## 사용 예

```
seru> echo "a   b" > out.txt
seru> sort < out.txt | tr a-z A-Z
A   B
seru> sleep 30
^Z
[1]  Stopped	sleep
seru> bg
[1]  sleep &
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

### 알려진 한계
- 작업별 프로세스 그룹(`setpgid`)·터미널 제어(`tcsetpgrp`)를 쓰지 않는다. `&`로 시작한 작업은 `fg` 후에도 Ctrl-C·Ctrl-Z를 무시하고, Ctrl-Z 후 `bg`로 돌린 작업은 다음 Ctrl-C에 함께 끝날 수 있다.
- 변수 확장(`$HOME`), `~`, 히스토리, `&&`·`;`는 지원하지 않는다.
- 파이프라인 안의 내장 명령은 PATH에서 찾는다 (`cd | cat` → Command not found).

## CI

`push`마다 GitHub Actions가 RHEL 9 호환 UBI 9 컨테이너에서 빌드·테스트·`make evidence`를 실행하고, 결과를 artifact `evidence-<커밋>`으로 보관한다.

## AI 활용 고지

생성형 AI(Anthropic Claude)가 코드, 테스트, 그림, 보고서 초안 작성에 사용되었다. 요구사항 해석과 설계 결정(확장 범위, access 고정 코드 유지, 캐시 제거 등)은 작성자가 정하고 검토하였다.
