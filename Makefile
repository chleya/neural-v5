# Neural-v5 测试Makefile

CC = gcc
CFLAGS = -Wall -Wextra -O2 -lm
TARGET = test_neural_v5_feature

.PHONY: all clean run

all: $(TARGET)

$(TARGET): test/test_neural_v5_feature.c neural_v5.c neural_v5_feature.c
	$(CC) $(CFLAGS) -I. -o $(TARGET) test/test_neural_v5_feature.c neural_v5.c neural_v5_feature.c

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
