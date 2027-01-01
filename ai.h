#ifndef AI_H
#define AI_H
#include <stddef.h>
#include "chatbot.h"

#define AI_TEXT 8192
#define AI_TURNS 6

typedef struct {
    char model[128];
    int port;
    Lang lang;
    int turns;
    char asked[AI_TURNS][2 * TEXT];
    char answered[AI_TURNS][AI_TEXT];
} Ai;

/* Returns 0 if the model name is unusable or is an Ollama cloud model. */
int ai_init(Ai *ai, const char *model, int port, Lang lang);
/* Returns 1 with the answer in out, or 0 with the reason in out. */
int ai_ask(Ai *ai, const char *question, char *out, size_t size);
/* Copy a JSON string field out of a reply, dropping terminal control characters. */
int ai_json_string(const char *json, const char *field, char *out, size_t size);

#endif
