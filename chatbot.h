#ifndef CHATBOT_H
#define CHATBOT_H
#include <stddef.h>

#define MAX_TOPICS 500
#define TEXT 512

typedef enum { LANG_EN, LANG_TR } Lang;

typedef struct {
    char keywords[TEXT];
    char answer[TEXT];
    char more[TEXT]; /* used for follow-up questions */
    int learned;     /* 1 if taught by the user */
} Topic;

typedef struct {
    Topic topics[MAX_TOPICS];
    int count;
    int last;        /* index of the last topic discussed, or -1 */
    int suggested;   /* topic offered with "Did you mean", or -1 */
    Lang lang;
    char name[64];
} Bot;

void bot_init(Bot *bot, Lang lang);
int bot_load(Bot *bot, const char *path, int learned);
int bot_add(Bot *bot, const char *keywords, const char *answer, const char *more, int learned);
/* Parse "keywords | answer | follow-up" and add it. Returns 1 on success. */
int bot_teach(Bot *bot, const char *text);
/* Remove taught topics that have this keyword. Returns how many were removed. */
int bot_forget(Bot *bot, const char *keyword);
/* Write the taught topics to a temporary file, then replace the old one. */
int bot_save_learned(const Bot *bot, const char *path);
/* Returns 1 if the bot knew an answer, 0 if it did not. out is always filled. */
int bot_reply(Bot *bot, const char *input, char *out, size_t size);

/* text.c */
void text_normalise(const char *in, char *out, size_t size);
void text_trim(char *s);
/* How well a question word matches a keyword: 0 (no match) to 100 (exact). */
int text_word_match(const char *word, const char *key);

/* calc.c */
typedef enum { CALC_NONE, CALC_OK, CALC_DIV_ZERO, CALC_TOO_BIG } CalcResult;
CalcResult calc_find(const char *input, Lang lang, double *value);

#endif
