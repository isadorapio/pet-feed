CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -pthread
petfeed: main.c petfeed.c petfeed.h
	$(CC) $(CFLAGS) main.c petfeed.c -o petfeed
clean:
	rm -f petfeed
.PHONY: clean
