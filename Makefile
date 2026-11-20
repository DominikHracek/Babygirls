CC = gcc
CFLAGS = -Wall -Wextra -std=c11  -D_POSIX_C_SOURCE=200809L -fsanitize=address -g
TARGET = compiler
SRCS = *.c

all: $(TARGET)
run: $(TARGET)
	./$(TARGET)
test: $(TARGET)
	COMPILER=./compiler IC=./ic26int ./run_tests.sh
$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS)

clean:
	rm -f $(TARGET)
doc:
	doxygen Doxyfile
