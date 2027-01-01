#include "ai.h"
#include "chatbot.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define S(en, tr) (bot.lang == LANG_TR ? (tr) : (en))

static Bot bot;
static Ai ai;

static int usage(const char *name) {
    fprintf(stderr, "Usage: %s [--lang en|tr] [--ai MODEL] [--ai-port PORT] [--learned FILE] [knowledge file]\n", name);
    return 2;
}

static void help(void) {
    puts(S("Ask a question, or use:\n"
           "  teach: keywords | answer | follow-up   teach me something (the follow-up is optional)\n"
           "  /forget keyword                        remove something you taught me\n"
           "  /topics                                list what I know about\n"
           "  /help                                  show this help\n"
           "  bye                                    leave",
           "Bir soru sorun ya da şunları kullanın:\n"
           "  öğret: anahtar kelimeler | cevap | devamı   bana bir şey öğretin (devamı isteğe bağlı)\n"
           "  /unut anahtar kelime                        öğrettiğiniz bir şeyi silin\n"
           "  /konular                                    bildiğim konuları listeleyin\n"
           "  /yardım                                     bu yardımı gösterin\n"
           "  hoşça kal                                   çıkın"));
}

/* If the message starts with this command, return the text after it. */
static const char *after(const char *line, const char *command) {
    size_t n = strlen(command);
    if (strncmp(line, command, n)) return NULL;
    if (command[n - 1] != ':' && line[n] && line[n] != ' ') return NULL;
    return line + n + strspn(line + n, " ");
}

static const char *either(const char *line, const char *a, const char *b, const char *c) {
    const char *r = after(line, a);
    if (!r) r = after(line, b);
    return r ? r : after(line, c);
}

static int leaving(const char *line) {
    static const char *const words[] = { " bye ", " goodbye ", " quit ", " exit ", " hosca kal ", " hoscakal ", " cikis ", NULL };
    char norm[2 * TEXT];
    text_normalise(line, norm, sizeof norm);
    for (int i = 0; words[i]; i++) if (!strcmp(norm, words[i])) return 1;
    return 0;
}

static void saved(const char *path, const char *done) {
    puts(bot_save_learned(&bot, path) ? done
         : S("Bot: Done for now, but I could not save it.", "Bot: Şimdilik tamam, ama kaydedemedim."));
}

int main(int argc, char **argv) {
    const char *path = NULL, *learned = NULL, *model = NULL;
    int port = 11434;
    Lang lang = LANG_EN;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--help")) { usage(argv[0]); return 0; }
        if (a[0] != '-') { path = a; continue; }
        if (++i >= argc) return usage(argv[0]);
        if (!strcmp(a, "--lang") && !strcmp(argv[i], "tr")) lang = LANG_TR;
        else if (!strcmp(a, "--lang") && !strcmp(argv[i], "en")) lang = LANG_EN;
        else if (!strcmp(a, "--ai")) model = argv[i];
        else if (!strcmp(a, "--ai-port")) port = atoi(argv[i]);
        else if (!strcmp(a, "--learned")) learned = argv[i];
        else return usage(argv[0]);
    }
    if (!path) path = lang == LANG_TR ? "knowledge.tr.txt" : "knowledge.txt";
    if (!learned) learned = lang == LANG_TR ? "learned.tr.txt" : "learned.txt";
#ifdef SIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
    bot_init(&bot, lang);
    if (model && !ai_init(&ai, model, port, lang)) {
        fputs("Cannot use that model or port. Choose a model stored on this computer, not a cloud model.\n", stderr);
        return 2;
    }
    if (!bot_load(&bot, path, 0)) fprintf(stderr, "Warning: no topics loaded from %s\n", path);
    bot_load(&bot, learned, 1);

    puts(S("Bot: Hello. Ask me a question, or type /help.", "Bot: Merhaba. Bir soru sorun ya da /yardım yazın."));
    if (model) printf(S("Bot: If I do not know, I will ask %s on this computer. It can make mistakes.\n",
                        "Bot: Bilmediğimde bu bilgisayardaki %s modeline soracağım. Hata yapabilir.\n"), ai.model);
    static char line[3 * TEXT], reply[AI_TEXT];
    for (;;) {
        const char *rest;
        printf("%s", S("You: ", "Siz: "));
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) { putchar('\n'); break; }
        if (!strchr(line, '\n') && !feof(stdin)) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {}
            puts(S("Bot: That message is too long for me.", "Bot: Bu mesaj benim için çok uzun."));
            continue;
        }
        text_trim(line);
        if (!line[0]) continue;
        if (leaving(line)) break;
        if ((rest = either(line, "teach:", "öğret:", "ogret:"))) {
            if (bot_teach(&bot, rest)) saved(learned, S("Bot: Thank you, I will remember that.", "Bot: Teşekkürler, bunu hatırlayacağım."));
            else puts(S("Bot: I could not learn that. Use: teach: keywords | answer",
                        "Bot: Bunu öğrenemedim. Şöyle yazın: öğret: anahtar kelimeler | cevap"));
        } else if ((rest = either(line, "/forget", "/unut", "/unut"))) {
            if (bot_forget(&bot, rest)) saved(learned, S("Bot: I have forgotten that.", "Bot: Bunu unuttum."));
            else puts(S("Bot: You have not taught me anything with that keyword.",
                        "Bot: Bana bu anahtar kelimeyle bir şey öğretmediniz."));
        } else if (either(line, "/topics", "/konular", "/konular")) {
            for (int i = 0; i < bot.count; i++) {
                const char *k = bot.topics[i].keywords;
                printf("  %.*s%s\n", (int)strcspn(k, ","), k, bot.topics[i].learned ? S(" (taught)", " (öğretildi)") : "");
            }
        } else if (either(line, "/help", "/yardım", "/yardim")) help();
        else if (line[0] == '/') puts(S("Bot: I do not know that command. Type /help.", "Bot: Bu komutu bilmiyorum. /yardım yazın."));
        else {
            int known = bot_reply(&bot, line, reply, sizeof reply);
            if (!known && model) {
                bot.last = bot.suggested = -1;
                printf("%s\n", S("Bot: Let me think...", "Bot: Düşünüyorum..."));
                fflush(stdout);
                if (ai_ask(&ai, line, reply, sizeof reply)) { printf("AI: %s\n", reply); continue; }
            }
            printf("Bot: %s\n", reply);
        }
    }
    puts(S("Bot: Goodbye.", "Bot: Hoşça kalın."));
    return 0;
}
