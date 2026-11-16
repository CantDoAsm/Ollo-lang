SRCDIR=./
default: main.c
	gcc $(SRCDIR)*.c -ggdb3 -Wno-unused-function -std=c99 -Wall -Wextra -pedantic -o main