CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -O2

all: chatbot

chatbot: main.c chatbot.c chatbot.h
	$(CC) $(CFLAGS) -o $@ main.c chatbot.c

test: test_chatbot.c chatbot.c chatbot.h
	$(CC) $(CFLAGS) -o test_chatbot test_chatbot.c chatbot.c
	./test_chatbot

clean:
	rm -f chatbot test_chatbot

.PHONY: all test clean
