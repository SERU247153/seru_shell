CC	= gcc
CFLAGS	= -std=c99 -D_XOPEN_SOURCE=700 -D_DEFAULT_SOURCE -Wall -Wextra -Werror -O2
SRCS	= seru_shell.c path.c
TARGET	= seru_shell

$(TARGET): $(SRCS) shell.h
	$(CC) $(CFLAGS) -o $@ $(SRCS)

clean:
	rm -f $(TARGET)

.PHONY: clean
