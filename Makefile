CC = gcc
CFLAGS = -Wall -Wextra -std=c11  -D_POSIX_C_SOURCE=200809L -fsanitize=address -g
TARGET = compiler

SRCS = if.c main.c while_if_condition.c parser.c hashtable.c scanner.c debug.c function.c while.c statement.c semantic.c symtable.c generator.c

all: $(TARGET)
run: $(TARGET)
	./$(TARGET)
$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS)

clean:
	rm -f $(TARGET)
doc:
	doxygen Doxyfile
