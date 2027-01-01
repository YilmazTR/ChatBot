CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -O2
LDLIBS ?= -lm
SOURCES = chatbot.c text.c calc.c ai.c

all: chatbot

chatbot: main.c $(SOURCES) chatbot.h ai.h
	$(CC) $(CFLAGS) -o $@ main.c $(SOURCES) $(LDLIBS)

test: test_chatbot.c $(SOURCES) chatbot.h ai.h
	$(CC) $(CFLAGS) -o test_chatbot test_chatbot.c $(SOURCES) $(LDLIBS)
	./test_chatbot

clean:
	rm -f chatbot test_chatbot

.PHONY: all test clean
