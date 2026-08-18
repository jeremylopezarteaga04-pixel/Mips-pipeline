CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -pedantic -O2

all: simulador

simulador: main.c mips.c mips.h
	$(CC) $(CFLAGS) main.c mips.c -o simulador

test: tests.c mips.c mips.h
	$(CC) $(CFLAGS) tests.c mips.c -o tests
	./tests

clean:
	rm -f simulador tests

.PHONY: all test clean
