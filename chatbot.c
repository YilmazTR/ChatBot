#include "chatbot.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define MAX_WORDS 128
#define T(bot, en, tr) ((bot)->lang == LANG_TR ? (tr) : (en))

typedef struct { char buf[2 * TEXT]; char *w[MAX_WORDS]; int n; } Words;

void bot_init(Bot *bot, Lang lang) {
    memset(bot, 0, sizeof *bot);
    bot->last = bot->suggested = -1;
    bot->lang = lang;
}

static void split(const char *in, Words *words) {
    words->n = 0;
    text_normalise(in, words->buf, sizeof words->buf);
    for (char *p = strtok(words->buf, " "); p && words->n < MAX_WORDS; p = strtok(NULL, " "))
        words->w[words->n++] = p;
}

int bot_add(Bot *bot, const char *keywords, const char *answer, const char *more, int learned) {
    Words check;
    split(keywords, &check);
    if (bot->count >= MAX_TOPICS || !check.n || !*answer) return 0;
    if (!more) more = "";
    if (strlen(keywords) >= TEXT || strlen(answer) >= TEXT || strlen(more) >= TEXT) return 0;
    Topic *t = &bot->topics[bot->count++];
    strcpy(t->keywords, keywords);
    strcpy(t->answer, answer);
    strcpy(t->more, more);
    t->learned = learned;
    return 1;
}

/* Topic format: keyword,keyword | answer | follow-up */
static int add_line(Bot *bot, char *line, int learned) {
    char *answer = strchr(line, '|');
    if (!answer) return 0;
    *answer++ = '\0';
    char *more = strchr(answer, '|');
    if (more) { *more++ = '\0'; text_trim(more); }
    text_trim(line);
    text_trim(answer);
    return bot_add(bot, line, answer, more, learned);
}

int bot_load(Bot *bot, const char *path, int learned) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[3 * TEXT + 16];
    int added = 0;
    while (fgets(line, sizeof line, f))
        if (line[0] != '#') added += add_line(bot, line, learned);
    fclose(f);
    return added;
}

int bot_teach(Bot *bot, const char *text) {
    char line[3 * TEXT + 16];
    if (strlen(text) >= sizeof line) return 0;
    strcpy(line, text);
    line[strcspn(line, "\r\n")] = '\0';
    text_trim(line);
    if (line[0] == '#') return 0; /* would be read back as a comment */
    return add_line(bot, line, 1);
}

int bot_forget(Bot *bot, const char *keyword) {
    char want[2 * TEXT], have[2 * TEXT], keys[TEXT];
    int kept = 0, removed = 0;
    text_normalise(keyword, want, sizeof want);
    for (int i = 0; i < bot->count; i++) {
        int match = 0;
        if (bot->topics[i].learned) {
            strcpy(keys, bot->topics[i].keywords);
            for (char *k = strtok(keys, ","); k; k = strtok(NULL, ",")) {
                text_normalise(k, have, sizeof have);
                if (!strcmp(want, have)) match = 1;
            }
        }
        if (match) { removed++; continue; }
        if (kept != i) bot->topics[kept] = bot->topics[i];
        kept++;
    }
    bot->count = kept;
    if (removed) bot->last = bot->suggested = -1;
    return removed;
}

int bot_save_learned(const Bot *bot, const char *path) {
    char temp[1024];
    if (snprintf(temp, sizeof temp, "%s.tmp", path) >= (int)sizeof temp) return 0;
    FILE *f = fopen(temp, "w");
    if (!f) return 0;
    for (int i = 0; i < bot->count; i++) {
        const Topic *t = &bot->topics[i];
        if (t->learned) fprintf(f, "%s | %s | %s\n", t->keywords, t->answer, t->more);
    }
    int ok = !ferror(f);
    if (fclose(f)) ok = 0;
#ifdef _WIN32
    if (ok) remove(path);
#endif
    if (!ok || rename(temp, path)) { remove(temp); return 0; }
    return 1;
}

/* Best score for a keyword phrase found as consecutive words in the question. */
static int phrase_score(const Words *q, const char *phrase) {
    Words key;
    int best = 0;
    split(phrase, &key);
    for (int start = 0; key.n && start + key.n <= q->n; start++) {
        int quality = 100, length = 0;
        for (int i = 0; i < key.n && quality; i++) {
            int m = text_word_match(q->w[start + i], key.w[i]);
            if (m < quality) quality = m;
            length += (int)strlen(key.w[i]);
        }
        if (quality * length > best) best = quality * length;
    }
    return best;
}

/* Split on commas by hand, because phrase_score uses strtok itself. */
static int topic_score(const Topic *t, const Words *q) {
    int score = 0;
    for (const char *k = t->keywords; *k;) {
        size_t n = strcspn(k, ",");
        char one[TEXT];
        memcpy(one, k, n);
        one[n] = '\0';
        score += phrase_score(q, one);
        k += n + (k[n] == ',');
    }
    return score;
}

/* The highest score wins. On a tie the newest topic wins, so taught answers can override. */
static int best_topic(const Bot *bot, const Words *q) {
    int best = -1, best_score = 1;
    for (int i = 0; i < bot->count; i++) {
        int score = topic_score(&bot->topics[i], q);
        if (score >= best_score) { best = i; best_score = score; }
    }
    return best;
}

/* A topic sharing at least one meaningful word with the question. */
static int near_topic(const Bot *bot, const Words *q) {
    static const char *const common[] = { "what", "your", "good", "with", "name", "about", "nedir", "nasil", "icin" };
    int best = -1, best_score = 0;
    for (int i = 0; i < bot->count; i++) {
        Words key;
        int score = 0;
        split(bot->topics[i].keywords, &key);
        for (int a = 0; a < q->n; a++) {
            int skip = strlen(q->w[a]) < 4;
            for (size_t c = 0; c < sizeof common / sizeof *common; c++) skip |= !strcmp(q->w[a], common[c]);
            for (int b = 0; b < key.n && !skip; b++) {
                int m = text_word_match(q->w[a], key.w[b]);
                if (m > score) score = m;
            }
        }
        if (score > best_score) { best = i; best_score = score; }
    }
    return best;
}

static int any(const char *norm, const char *const *phrases) {
    char needle[TEXT];
    for (; *phrases; phrases++) {
        snprintf(needle, sizeof needle, " %s ", *phrases);
        if (strstr(norm, needle)) return 1;
    }
    return 0;
}

/* Read a name from the original text, so its letters and accents are kept. */
static int learn_name(Bot *bot, const char *input) {
    static const char *const en[] = { "my name is ", NULL };
    static const char *const tr[] = { "benim adım ", "benim adim ", "adım ", "adim ", "ismim ", NULL };
    for (const char *const *p = bot->lang == LANG_TR ? tr : en; *p; p++) {
        size_t n = strlen(*p);
        for (const char *s = input; *s; s++) {
            size_t i = 0;
            if (s != input && s[-1] != ' ') continue;
            while (i < n && tolower((unsigned char)s[i]) == (unsigned char)(*p)[i]) i++;
            if (i < n) continue;
            if (bot->lang == LANG_TR && s != input && **p != 'b') continue; /* "adım" also means "step" */
            s += n;
            s += strspn(s, " ");
            size_t len = strcspn(s, " .,!?;:\r\n");
            if (!len || len + 2 > sizeof bot->name) return 0;
            if (bot->lang == LANG_TR && *s == 'i')
                snprintf(bot->name, sizeof bot->name, "İ%.*s", (int)len - 1, s + 1);
            else {
                snprintf(bot->name, sizeof bot->name, "%.*s", (int)len, s);
                if ((unsigned char)bot->name[0] < 128) bot->name[0] = (char)toupper((unsigned char)bot->name[0]);
            }
            return 1;
        }
    }
    return 0;
}

static void tell_time(const Bot *bot, char *out, size_t size) {
    static const char *const days[] = { "Pazar", "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi" };
    static const char *const months[] = { "Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran", "Temmuz",
                                          "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık" };
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (!t) snprintf(out, size, "%s", T(bot, "I cannot read the clock.", "Saati okuyamıyorum."));
    else if (bot->lang == LANG_TR)
        snprintf(out, size, "Saat %02d:%02d, %d %s %d %s.", t->tm_hour, t->tm_min, t->tm_mday,
                 months[t->tm_mon], t->tm_year + 1900, days[t->tm_wday]);
    else strftime(out, size, "It is %H:%M on %A, %d %B %Y.", t);
}

int bot_reply(Bot *bot, const char *input, char *out, size_t size) {
    static const char *const ask_name[] = { "what is my name", "whats my name", "adim ne", "adim neydi", "ismim ne", NULL };
    static const char *const ask_time[] = { "what time is it", "what is the time", "whats the time", "what day is it",
        "what day is today", "what is the date", "whats the date", "todays date", "saat kac", "bugun gunlerden ne",
        "bugunun tarihi", "tarih ne", NULL };
    static const char *const ask_more[] = { "tell me more", "what about that", "daha fazla", "biraz daha", NULL };
    static const char *const short_more[] = { "more", "why", "and then", "neden", "niye", "devam", NULL };
    static const char *const yes[] = { "yes", "yeah", "yep", "evet", NULL };
    char norm[2 * TEXT];
    Words q;
    text_normalise(input, norm, sizeof norm);
    split(input, &q);
    int suggested = bot->suggested;
    bot->suggested = -1;

    if (suggested >= 0 && q.n <= 2 && any(norm, yes)) {
        bot->last = suggested;
        snprintf(out, size, "%s", bot->topics[suggested].answer);
        return 1;
    }
    if (any(norm, ask_name)) {
        if (bot->name[0]) snprintf(out, size, T(bot, "Your name is %s.", "Adınız %s."), bot->name);
        else snprintf(out, size, "%s", T(bot, "You have not told me your name yet.", "Bana adınızı henüz söylemediniz."));
        return 1;
    }
    if (learn_name(bot, input)) {
        snprintf(out, size, T(bot, "Nice to meet you, %s.", "Tanıştığımıza memnun oldum, %s."), bot->name);
        return 1;
    }
    if (any(norm, ask_time)) { tell_time(bot, out, size); return 1; }

    double value;
    switch (calc_find(input, bot->lang, &value)) {
    case CALC_OK:
        snprintf(out, size, "%.10g", value);
        if (bot->lang == LANG_TR) for (char *p = out; *p; p++) if (*p == '.') *p = ',';
        return 1;
    case CALC_DIV_ZERO:
        snprintf(out, size, "%s", T(bot, "I cannot divide by zero.", "Sıfıra bölemem."));
        return 1;
    case CALC_TOO_BIG:
        snprintf(out, size, "%s", T(bot, "I cannot work that out.", "Bunu hesaplayamıyorum."));
        return 1;
    case CALC_NONE: break;
    }

    int found = best_topic(bot, &q);
    if (found < 0 && bot->last >= 0 && (any(norm, ask_more) || (q.n <= 3 && any(norm, short_more)))) {
        const Topic *t = &bot->topics[bot->last];
        snprintf(out, size, "%s", t->more[0] ? t->more
                 : T(bot, "That is all I know about it so far.", "Bu konuda şimdilik bildiğim bu kadar."));
        return 1;
    }
    if (found >= 0) {
        bot->last = found;
        snprintf(out, size, "%s", bot->topics[found].answer);
        return 1;
    }
    bot->suggested = near_topic(bot, &q);
    if (bot->suggested >= 0) {
        const char *k = bot->topics[bot->suggested].keywords;
        snprintf(out, size, T(bot, "I am not sure. Did you mean \"%.*s\"? Say yes, or ask another way.",
                 "Emin değilim. \"%.*s\" mi demek istediniz? Evet deyin ya da başka türlü sorun."),
                 (int)strcspn(k, ","), k);
    } else snprintf(out, size, "%s", T(bot, "I do not know that yet. You can teach me: teach: keywords | answer",
                    "Bunu henüz bilmiyorum. Bana öğretebilirsiniz: öğret: anahtar kelimeler | cevap"));
    return 0;
}
