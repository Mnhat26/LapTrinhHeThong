# Makefile cho finfo - chạy được với cả BSD make (NetBSD) và GNU make (Linux).
# Chỉ dùng cú pháp chung của hai bên: luật ngầm định .c -> .o có sẵn.

PROG   = finfo
OBJS   = main.o mode.o info.o walk.o
CFLAGS = -Wall -Wextra -O2 -g

all: $(PROG)

$(PROG): $(OBJS)
	$(CC) $(CFLAGS) -o $(PROG) $(OBJS)

main.o: main.c finfo.h
mode.o: mode.c finfo.h
info.o: info.c finfo.h
walk.o: walk.c finfo.h

test: $(PROG)
	sh tests/test.sh ./$(PROG)

clean:
	rm -f $(PROG) $(OBJS)

.PHONY: all test clean
