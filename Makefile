CC	= gcc
CFLAGS	= -std=c99 -D_XOPEN_SOURCE=700 -D_DEFAULT_SOURCE -Wall -Wextra -Werror -O2
SRCS	= seru_shell.c path.c exec.c ipc.c
TARGET	= seru_shell

all: $(TARGET) myshell

$(TARGET): $(SRCS) shell.h
	$(CC) $(CFLAGS) -o $@ $(SRCS)

myshell: $(TARGET)
	ln -sf $(TARGET) $@

clean:
	rm -f $(TARGET) myshell

.PHONY: all clean
