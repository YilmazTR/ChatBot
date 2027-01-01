#include "chatbot.h"
#include <stdio.h>
#include <string.h>

static Bot bot;

static void teach(const char *text, const char *path) {
    char line[3 * TEXT];
    snprintf(line, sizeof line, "%s", text);
    while (*line == ' ') memmove(line, line + 1, strlen(line));
    char *answer = strchr(line, '|');
    if (!answer) { puts("Bot: Use: teach: keywords | answer"); return; }
    *answer++ = '\0';
    while (*answer == ' ') answer++;
    if (!bot_add(&bot, line, answer, "")) { puts("Bot: I could not learn that."); return; }
    FILE *f = fopen(path, "a");
    if (f) { fprintf(f, "%s | %s\n", line, answer); fclose(f); puts("Bot: Thank you, I will remember that."); }
    else puts("Bot: Learned for now, but I could not save it.");
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "knowledge.txt";
    bot_init(&bot);
    if (!bot_load(&bot, path)) fprintf(stderr, "Warning: no topics loaded from %s\n", path);
    puts("Bot: Hello. Ask me a basic question, or type 'bye' to leave.");
    char line[TEXT], reply[TEXT];
    for (;;) {
        printf("You: ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) break;
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0]) continue;
        if (!strcmp(line, "bye") || !strcmp(line, "quit") || !strcmp(line, "exit")) break;
        if (!strncmp(line, "teach:", 6)) { teach(line + 6, path); continue; }
        bot_reply(&bot, line, reply, sizeof reply);
        printf("Bot: %s\n", reply);
    }
    puts("Bot: Goodbye.");
    return 0;
}
