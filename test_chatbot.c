#undef NDEBUG
#include "ai.h"
#include "chatbot.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Bot bot;
static char out[TEXT];
static const char *ask(const char *q) { bot_reply(&bot, q, out, sizeof out); return out; }
static int is(const char *q, const char *want) {
    if (!strcmp(ask(q), want)) return 1;
    printf("%s -> %s (wanted %s)\n", q, out, want);
    return 0;
}
static int has(const char *q, const char *want) {
    if (strstr(ask(q), want)) return 1;
    printf("%s -> %s (wanted %s)\n", q, out, want);
    return 0;
}

static void english(void) {
    bot_init(&bot, LANG_EN);
    assert(bot_load(&bot, "knowledge.txt", 0) >= 15);
    assert(has("What is phishing?", "Phishing"));
    assert(has("Tell me more", "sender"));
    assert(has("How do I make a STRONG password?", "unique"));
    assert(has("why?", "two-step"));
    assert(has("this", "do not know")); /* "hi" must not match inside "this" */
    /* typing mistakes and plurals */
    assert(has("what is phising", "Phishing"));
    assert(has("waht about pasword", "unique"));
    assert(has("are my passwords safe", "unique"));
    assert(has("why is the sky blue", "do not know")); /* a new question, not a follow-up */
    /* names */
    assert(has("what is my name", "not told"));
    ask("My name is ada.");
    assert(is("What is my name?", "Your name is Ada."));
    /* suggestions */
    assert(has("is my english ok", "Did you mean"));
    assert(has("yes", "every day"));
    assert(has("yes", "do not know"));
}

static void sums(void) {
    assert(is("What is 12 * 8?", "96"));
    assert(has("10 / 0", "zero"));
    assert(is("2 + 3 * 4", "14"));
    assert(is("(2 + 3) * 4 =", "20"));
    assert(is("2 ^ 3 ^ 2", "512"));
    assert(is("-2 ^ 2", "-4"));
    assert(is("what is 20% of 150?", "30"));
    assert(is("1,500 + 0.5", "1500.5"));
    assert(is("seven? no, 7 times 6", "42"));
    assert(is("10 divided by 4 please", "2.5"));
    assert(is("5-3", "2"));
    assert(is("9 ^ 9 ^ 9", "I cannot work that out."));
    double v;
    assert(calc_find("2026-01-02", LANG_EN, &v) == CALC_NONE);
    assert(calc_find("I have 3 cats", LANG_EN, &v) == CALC_NONE);
    assert(calc_find("covid-19", LANG_EN, &v) == CALC_NONE);
    assert(calc_find("3 +", LANG_EN, &v) == CALC_NONE);
    char deep[400];
    memset(deep, '(', sizeof deep);
    deep[sizeof deep - 1] = '\0';
    assert(calc_find(deep, LANG_EN, &v) == CALC_NONE);
}

static void teaching(void) {
    const char *path = "test_learned.tmp";
    assert(bot_teach(&bot, " capital of canada | Ottawa. | It is in Ontario. "));
    assert(is("What's the capital of Canada?", "Ottawa."));
    assert(is("tell me more", "It is in Ontario."));
    assert(bot_teach(&bot, "phishing | My own answer."));
    assert(is("phishing", "My own answer.")); /* taught answers win */
    assert(!bot_teach(&bot, "no answer"));
    assert(!bot_teach(&bot, " | empty keyword"));
    assert(!bot_teach(&bot, "?? | no usable keyword"));
    assert(!bot_teach(&bot, "# note | would be a comment"));
    assert(bot_save_learned(&bot, path));
    static Bot again;
    bot_init(&again, LANG_EN);
    assert(bot_load(&again, path, 1) == 2);
    assert(!strcmp(again.topics[0].more, "It is in Ontario."));
    remove(path);
    assert(bot_forget(&bot, "PHISHING") == 1);
    assert(has("phishing", "trick")); /* built-in topics stay */
    assert(bot_forget(&bot, "phishing") == 0);
}

static void turkish(void) {
    bot_init(&bot, LANG_TR);
    assert(bot_load(&bot, "knowledge.tr.txt", 0) >= 15);
    assert(has("Şifre nasıl olmalı?", "uzun"));
    assert(has("SIFRE", "uzun")); /* works without Turkish letters */
    assert(has("şifremi nasıl seçmeliyim", "uzun"));
    assert(has("neden?", "iki adımlı"));
    assert(is("12 çarpı 8 kaç eder?", "96"));
    assert(is("2,5 + 1", "3,5"));
    assert(is("1.500 + 1", "1501"));
    assert(has("adım ne", "söylemediniz"));
    ask("Benim adım ışıl.");
    assert(is("Adım ne?", "Adınız ışıl."));
    ask("adım irem");
    assert(is("Adım ne?", "Adınız İrem."));
    ask("bana adım adım anlat");
    assert(is("Adım ne?", "Adınız İrem.")); /* "adım" also means "step" */
    assert(has("saat kaç", "Saat "));
}

static void ai_replies(void) {
    static Ai ai;
    char s[64], tiny[6];
    assert(ai_init(&ai, "llama3.2", 11434, LANG_EN));
    assert(!ai_init(&ai, "gpt-oss:120b-cloud", 11434, LANG_EN));
    assert(!ai_init(&ai, "", 11434, LANG_EN));
    assert(!ai_init(&ai, "llama3.2", 0, LANG_EN));
    assert(ai_json_string("{\"message\":{\"role\":\"assistant\",\"content\":\"a \\\"b\\\"\\n\\u015f \\ud83d\\ude00\"}}", "content", s, sizeof s));
    assert(!strcmp(s, "a \"b\"\nş 😀"));
    assert(ai_json_string("{\"content\" : \"\\u001b[31mred\"}", "content", s, sizeof s));
    assert(!strcmp(s, "[31mred"));
    assert(ai_json_string("{\"content\":\"abcdşş\"}", "content", tiny, sizeof tiny));
    assert(!strcmp(tiny, "abcd"));
    assert(!ai_json_string("{\"error\":\"x\"}", "content", s, sizeof s));
    assert(!ai_json_string("{\"content\":\"\\u12\"}", "content", s, sizeof s));
}

int main(void) {
    english();
    sums();
    teaching();
    turkish();
    ai_replies();
    puts("All chatbot tests passed.");
    return 0;
}
