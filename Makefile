CC      ?= gcc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror
LDLIBS   = -pthread

SRCS = seru_shell.c io.c path.c exec.c pipe.c job.c builtin.c
OBJS = $(SRCS:.c=.o)
HDRS = shell.h io.h path.h exec.h pipe.h job.h builtin.h

.PHONY: all debug test evidence clean

all: seru_shell

seru_shell: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDLIBS)

$(OBJS): $(HDRS)

debug: CFLAGS = -std=c99 -g -O0 -Wall -Wextra -fsanitize=address,undefined
debug:
	rm -f seru_shell $(OBJS)
	$(MAKE) CFLAGS="$(CFLAGS)" seru_shell

tests/test_seru: tests/test_seru.c
	$(CC) $(CFLAGS) -o $@ $<

test: seru_shell tests/test_seru
	./tests/test_seru ./seru_shell

evidence: clean
	mkdir -p evidence
	{ date; hostname; uname -a; head -3 /etc/os-release; id; \
	  $(CC) --version | head -1; } > evidence/0_env.txt
	sha256sum $(SRCS) $(HDRS) Makefile .myshell > evidence/1_sha256.txt
	$(MAKE) seru_shell 2>&1 | tee evidence/2_build.log
	sha256sum seru_shell >> evidence/1_sha256.txt
	$(MAKE) tests/test_seru
	./tests/test_seru ./seru_shell | tee evidence/3_test.log
	ls -i .myshell > evidence/4_inode.txt
	printf 'date\nnosuch\ncd /nonexist\nexit\n' | \
	  strace -f -tt -v -o evidence/5_strace.log ./seru_shell \
	  > evidence/5_output.txt 2>&1
	@echo "evidence/ 에 저장됨"

clean:
	rm -f seru_shell $(OBJS) tests/test_seru
