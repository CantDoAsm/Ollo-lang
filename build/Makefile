# Compiler and flags
CC = gcc
CFLAGS=-Wall -Wextra -fsanitize=address,undefined -Wuse-after-free\
										-Wstrict-prototypes -I../include
LDFLAGS=-fsanitize=address,undefined

TARGET = ollo
SRCDIR = ../src
SRCS = $(wildcard $(SRCDIR)/*.c)
OBJS = $(notdir $(SRCS:.c=.o))


all: $(TARGET)

# Link all object files into the final executable
$(TARGET): $(OBJS)
	$(CC) $^ $(LDFLAGS) -o $@

%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# Clean up generated files
clean:
	rm -f $(OBJS) $(TARGET)

# Phony targets
.PHONY: all clean
