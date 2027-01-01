#include "chatbot.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Bot bot;
static char out[TEXT];
static const char *ask(const char *q) { bot_reply(&bot, q, out, sizeof out); return out; }

int main(void) {
    bot_init(&bot);
    assert(bot_load(&bot, "knowledge.txt") >= 9);
    assert(strstr(ask("What is phishing?"), "Phishing"));
    assert(strstr(ask("Tell me more"), "sender"));
    assert(strstr(ask("How do I make a STRONG password?"), "unique"));
    assert(strstr(ask("why?"), "two-step"));
    assert(!strcmp(ask("What is 12 * 8?"), "96"));
    assert(strstr(ask("10 / 0"), "zero"));
    ask("My name is Ada.");
    assert(strstr(ask("What is my name?"), "Ada"));
    assert(strstr(ask("this"), "do not know")); /* "hi" must not match inside "this" */
    assert(bot_add(&bot, "capital of canada", "Ottawa.", ""));
    assert(!strcmp(ask("What's the capital of Canada?"), "Ottawa."));
    puts("All chatbot tests passed.");
    return 0;
}
