# seru_shell

`.myshell`의 PATH를 순차 탐색해 `access(2)`로 명령을 찾고 `fork → execv → waitpid`로 실행하는 미니 셸.
시스템 프로그래밍 과제 (한밭대학교 정보통신공학과, 2026).

## 빌드와 실행

```bash
make            # gcc -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror
make test       # 자동 테스트 22종
./seru_shell
make evidence   # 실행 환경·해시·strace 기록을 evidence/에 생성
```

필요: gcc, make, glibc 2.34 이상 (RHEL 9 / Fedora / Ubuntu 22.04+). x86_64 권장 — AArch64에는 `access` 시스템콜 번호가 없어 strace에 `faccessat`으로 보인다.

## 구조

| 파일 | 역할 | 시스템콜 |
|---|---|---|
| `seru_shell.c` | 입력 루프, 토큰 분리 | `sigaction` |
| `path.c` | `.myshell` 적재·재적재, PATH 탐색 | `getcwd open fstat read close stat access` |
| `exec.c` | 포그라운드 실행 | `fork execv waitpid _exit` |
| `builtin.c` | `exit` `quit` `cd` `jobs` | `chdir` |
| `job.c` | 백그라운드 작업 (세마포어 슬롯 4개, 과제 범위 외 확장) | `sigprocmask fork waitpid` |
| `io.c` | 버퍼 없는 입출력 | `read write` |

## CI

`push`마다 GitHub Actions가 RHEL 9 호환 UBI 9 컨테이너에서 빌드·테스트·`make evidence`를 실행하고, 결과를 artifact `evidence-<커밋>`으로 보관한다.

## AI 활용 고지

생성형 AI(Anthropic Claude)가 코드, 테스트, 그림, 보고서 초안 작성에 사용되었다. 요구사항 해석과 설계 결정(확장 범위, access 고정 코드 유지, 캐시 제거 등)은 작성자가 정하고 검토하였다.
