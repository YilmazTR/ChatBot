#ifndef CHATBOT_H
#define CHATBOT_H
#include <stddef.h>

#define MAX_TOPICS 200
#define TEXT 256

typedef struct {
    char keywords[TEXT];
    char answer[TEXT];
    char more[TEXT]; /* used for follow-up questions */
} Topic;

typedef struct {
    Topic topics[MAX_TOPICS];
    int count;
    int last;        /* index of the last topic discussed, or -1 */
    char name[64];
} Bot;

void bot_init(Bot *bot);
int bot_load(Bot *bot, const char *path);
int bot_add(Bot *bot, const char *keywords, const char *answer, const char *more);
void bot_reply(Bot *bot, const char *input, char *out, size_t size);

#endif
