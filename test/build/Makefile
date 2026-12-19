# Compiler and flags
CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -fsanitize=address,undefined -Wuse-after-free -Wundef -Wstrict-prototypes -I../../include -I..
LDFLAGS = -fsanitize=address,undefined

TARGET = test
TESTDIR = ..
SRCDIR = ../../src
TEST_SRCS = $(wildcard $(TESTDIR)/*.c)
SRC_SRCS = $(filter-out $(SRCDIR)/main.c,$(wildcard $(SRCDIR)/*.c))
SRCS = $(TEST_SRCS) $(SRC_SRCS)
OBJS = $(notdir $(SRCS:.c=.o))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $^ $(LDFLAGS) -o $@

%.o: $(TESTDIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
