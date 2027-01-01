#include "chatbot.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

void bot_init(Bot *bot) {
    memset(bot, 0, sizeof *bot);
    bot->last = -1;
}

/* Lower-case, drop punctuation and surround with spaces so whole words can be matched. */
static void normalise(const char *in, char *out, size_t size) {
    size_t n = 0;
    out[n++] = ' ';
    for (; *in && n + 2 < size; in++) {
        unsigned char c = (unsigned char)*in;
        if (isalnum(c) || c >= 128) out[n++] = (char)tolower(c);
        else if (c == '\'') continue;
        else if (out[n - 1] != ' ') out[n++] = ' ';
    }
    if (out[n - 1] != ' ') out[n++] = ' ';
    out[n] = '\0';
}

static int contains(const char *norm, const char *phrase) {
    char needle[TEXT];
    normalise(phrase, needle, sizeof needle);
    return strlen(needle) > 2 && strstr(norm, needle) != NULL;
}

int bot_add(Bot *bot, const char *keywords, const char *answer, const char *more) {
    if (bot->count >= MAX_TOPICS || !*keywords || !*answer) return 0;
    Topic *t = &bot->topics[bot->count++];
    snprintf(t->keywords, TEXT, "%s", keywords);
    snprintf(t->answer, TEXT, "%s", answer);
    snprintf(t->more, TEXT, "%s", more ? more : "");
    return 1;
}

static void rtrim(char *s) {
    if (!s) return;
    size_t n = strlen(s);
    while (n && s[n - 1] == ' ') s[--n] = '\0';
}

/* File format, one topic per line: keyword,keyword | answer | follow-up */
int bot_load(Bot *bot, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[3 * TEXT];
    int added = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '#' || !line[0]) continue;
        char *answer = strchr(line, '|');
        if (!answer) continue;
        *answer++ = '\0';
        char *more = strchr(answer, '|');
        if (more) *more++ = '\0';
        while (*answer == ' ') answer++;
        while (more && *more == ' ') more++;
        rtrim(line);
        rtrim(answer);
        rtrim(more);
        added += bot_add(bot, line, answer, more);
    }
    fclose(f);
    return added;
}

/* The topic whose keyword phrases cover the most characters of the question wins. */
static int best_topic(const Bot *bot, const char *norm) {
    int best = -1;
    size_t best_score = 0;
    for (int i = 0; i < bot->count; i++) {
        char keys[TEXT];
        snprintf(keys, sizeof keys, "%s", bot->topics[i].keywords);
        size_t score = 0;
        for (char *k = strtok(keys, ","); k; k = strtok(NULL, ","))
            if (contains(norm, k)) score += strlen(k);
        if (score > best_score || (score && score == best_score)) { best = i; best_score = score; }
    }
    return best;
}

void bot_reply(Bot *bot, const char *input, char *out, size_t size) {
    char norm[2 * TEXT];
    normalise(input, norm, sizeof norm);

    const char *intro = strstr(norm, " my name is ");
    if (intro) {
        snprintf(bot->name, sizeof bot->name, "%s", intro + 12);
        bot->name[strcspn(bot->name, " ")] = '\0';
        if (bot->name[0]) {
            bot->name[0] = (char)toupper((unsigned char)bot->name[0]);
            snprintf(out, size, "Nice to meet you, %s.", bot->name);
            return;
        }
    }
    if (contains(norm, "what is my name")) {
        if (bot->name[0]) snprintf(out, size, "Your name is %s.", bot->name);
        else snprintf(out, size, "You have not told me your name yet.");
        return;
    }
    if (contains(norm, "what time") || contains(norm, "what day") || contains(norm, "what is the date")) {
        time_t now = time(NULL);
        strftime(out, size, "It is %H:%M on %A, %d %B %Y.", localtime(&now));
        return;
    }
    double a, b;
    char op;
    if (sscanf(input, "%*[^0-9-]%lf %c %lf", &a, &op, &b) == 3 || sscanf(input, "%lf %c %lf", &a, &op, &b) == 3) {
        if (op == '+') { snprintf(out, size, "%g", a + b); return; }
        if (op == '-') { snprintf(out, size, "%g", a - b); return; }
        if (op == '*' || op == 'x') { snprintf(out, size, "%g", a * b); return; }
        if (op == '/') {
            if (b == 0) snprintf(out, size, "I cannot divide by zero.");
            else snprintf(out, size, "%g", a / b);
            return;
        }
    }

    int found = best_topic(bot, norm);
    int follow_up = contains(norm, "tell me more") || contains(norm, "more") || contains(norm, "and then")
                    || contains(norm, "why") || contains(norm, "what about that");
    if (found < 0 && follow_up && bot->last >= 0) {
        const Topic *t = &bot->topics[bot->last];
        snprintf(out, size, "%s", t->more[0] ? t->more : "That is all I know about it so far.");
        return;
    }
    if (found >= 0) {
        bot->last = found;
        snprintf(out, size, "%s", bot->topics[found].answer);
        return;
    }
    snprintf(out, size, "I do not know that yet. You can teach me: teach: keywords | answer");
}
