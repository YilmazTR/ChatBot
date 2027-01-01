/* Optional answers from a model running in Ollama on this computer (127.0.0.1 only). */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#include "ai.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ai_init(Ai *ai, const char *model, int port, Lang lang) {
    size_t n = strlen(model);
    memset(ai, 0, sizeof *ai);
    if (!n || n >= sizeof ai->model || port < 1 || port > 65535) return 0;
    if (n >= 5 && !strcmp(model + n - 5, "cloud")) return 0; /* these run on a remote server */
    strcpy(ai->model, model);
    ai->port = port;
    ai->lang = lang;
    return 1;
}

static int hex4(const char *p, unsigned *v) {
    *v = 0;
    for (int i = 0; i < 4; i++) {
        unsigned char c = (unsigned char)p[i];
        if (!isxdigit(c)) return 0;
        *v = *v * 16 + (unsigned)(isdigit(c) ? c - '0' : tolower(c) - 'a' + 10);
    }
    return 1;
}

int ai_json_string(const char *json, const char *field, char *out, size_t size) {
    char key[64];
    size_t n = 0;
    snprintf(key, sizeof key, "\"%s\"", field);
    const char *p = json;
    for (;;) {
        p = strstr(p, key);
        if (!p) return 0;
        p += strlen(key);
        p += strspn(p, " \t\r\n");
        if (*p != ':') continue;
        p++;
        p += strspn(p, " \t\r\n");
        if (*p == '"') { p++; break; }
    }
    while (*p && *p != '"') {
        unsigned c = (unsigned char)*p++;
        char u[4];
        int len = 1;
        u[0] = (char)c;
        if (c == '\\') {
            c = (unsigned char)*p;
            if (!c) return 0;
            p++;
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
            else if (c == 'r' || c == 'b' || c == 'f') continue;
            else if (c == 'u') {
                unsigned low;
                if (!hex4(p, &c)) return 0;
                p += 4;
                if (c >= 0xD800 && c < 0xDC00 && p[0] == '\\' && p[1] == 'u' && hex4(p + 2, &low)
                    && low >= 0xDC00 && low < 0xE000) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                    p += 6;
                } else if (c >= 0xD800 && c < 0xE000) c = '?';
            }
            if (c < 0x80) u[0] = (char)c;
            else if (c < 0xA0) continue; /* control characters */
            else if (c < 0x800) { len = 2; u[0] = (char)(0xC0 | c >> 6); }
            else if (c < 0x10000) { len = 3; u[0] = (char)(0xE0 | c >> 12); }
            else { len = 4; u[0] = (char)(0xF0 | c >> 18); }
            for (int i = 1; i < len; i++) u[i] = (char)(0x80 | (c >> (6 * (len - 1 - i)) & 0x3F));
        }
        if (len == 1 && ((c < 32 && c != '\n' && c != '\t') || c == 127)) continue;
        if (n + (size_t)len >= size) break;
        memcpy(out + n, u, (size_t)len);
        n += (size_t)len;
    }
    /* If the text was cut short, do not leave half a character at the end. */
    if (*p && *p != '"') {
        size_t i = n;
        while (i && ((unsigned char)out[i - 1] & 0xC0) == 0x80) i--;
        if (i && (unsigned char)out[i - 1] >= 0xC0) n = i - 1;
    }
    out[n] = '\0';
    return 1;
}

#ifdef _WIN32
int ai_ask(Ai *ai, const char *question, char *out, size_t size) {
    (void)ai; (void)question;
    snprintf(out, size, "AI mode needs macOS, Linux or WSL.");
    return 0;
}
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

typedef struct { char *s; size_t n, cap; int failed; } Buf;

static void put(Buf *b, const char *s, size_t n) {
    if (b->failed) return;
    if (b->n + n + 1 > b->cap) {
        size_t cap = (b->n + n + 1) * 2;
        char *bigger = realloc(b->s, cap);
        if (!bigger) { b->failed = 1; return; }
        b->s = bigger;
        b->cap = cap;
    }
    memcpy(b->s + b->n, s, n);
    b->n += n;
    b->s[b->n] = '\0';
}

static void puts_raw(Buf *b, const char *s) { put(b, s, strlen(s)); }

static void put_json(Buf *b, const char *s) {
    puts_raw(b, "\"");
    for (; *s; s++) {
        char e[8];
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { e[0] = '\\'; e[1] = (char)c; put(b, e, 2); }
        else if (c < 32) { snprintf(e, sizeof e, "\\u%04x", c); puts_raw(b, e); }
        else put(b, s, 1);
    }
    puts_raw(b, "\"");
}

static void put_message(Buf *b, const char *role, const char *text) {
    puts_raw(b, "{\"role\":\"");
    puts_raw(b, role);
    puts_raw(b, "\",\"content\":");
    put_json(b, text);
    puts_raw(b, "}");
}

static int send_all(int fd, const char *s, size_t n) {
    while (n) {
        ssize_t k = send(fd, s, n, 0);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return 0;
        s += k;
        n -= (size_t)k;
    }
    return 1;
}

int ai_ask(Ai *ai, const char *question, char *out, size_t size) {
    Buf body = {0}, reply = {0};
    int ok = 0, fd = -1;
    const int tr = ai->lang == LANG_TR;
    puts_raw(&body, "{\"stream\":false,\"model\":");
    put_json(&body, ai->model);
    puts_raw(&body, ",\"messages\":[");
    put_message(&body, "system", tr
        ? "Kısa, açık ve Türkçe yanıt ver. Emin değilsen bunu söyle. Düz metin kullan."
        : "Answer briefly, in clear and simple English. Say so if you are unsure. Use plain text.");
    for (int i = 0; i < ai->turns; i++) {
        puts_raw(&body, ",");
        put_message(&body, "user", ai->asked[i]);
        puts_raw(&body, ",");
        put_message(&body, "assistant", ai->answered[i]);
    }
    puts_raw(&body, ",");
    put_message(&body, "user", question);
    puts_raw(&body, "]}");
    snprintf(out, size, "%s", tr ? "Ollama'ya ulaşamadım. Çalıştığından emin olun."
                                 : "I could not reach Ollama. Check that it is running.");
    if (body.failed) goto done;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) goto done;
#ifdef SO_NOSIGPIPE
    int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
    struct timeval wait = { 180, 0 }; /* the first answer is slow while the model loads */
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof wait);
    struct sockaddr_in to = {0};
    to.sin_family = AF_INET;
    to.sin_port = htons((unsigned short)ai->port);
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (struct sockaddr *)&to, sizeof to)) goto done;

    char head[256], part[4096];
    /* HTTP/1.0 keeps the reply simple: no chunks, and the server closes the connection. */
    snprintf(head, sizeof head, "POST /api/chat HTTP/1.0\r\nHost: 127.0.0.1:%d\r\n"
             "Content-Type: application/json\r\nContent-Length: %zu\r\n\r\n", ai->port, body.n);
    if (!send_all(fd, head, strlen(head)) || !send_all(fd, body.s, body.n)) goto done;
    for (;;) {
        ssize_t k = recv(fd, part, sizeof part, 0);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) goto done;
        if (k == 0) break;
        put(&reply, part, (size_t)k);
        if (reply.failed || reply.n > 4u * 1024 * 1024) goto done;
    }
    char *json = reply.s ? strstr(reply.s, "\r\n\r\n") : NULL;
    int status = 0;
    if (!json || sscanf(reply.s, "HTTP/%*s %d", &status) != 1) goto done;
    if (status != 200) {
        char why[256];
        if (ai_json_string(json, "error", why, sizeof why))
            snprintf(out, size, tr ? "Ollama yanıtı: %s" : "Ollama said: %s", why);
        goto done;
    }
    char answer[AI_TEXT];
    if (!ai_json_string(json, "content", answer, sizeof answer)) goto done;
    text_trim(answer);
    if (!answer[0]) {
        snprintf(out, size, "%s", tr ? "Model boş bir yanıt verdi." : "The model gave an empty answer.");
        goto done;
    }
    if (ai->turns == AI_TURNS) {
        memmove(ai->asked[0], ai->asked[1], sizeof ai->asked - sizeof ai->asked[0]);
        memmove(ai->answered[0], ai->answered[1], sizeof ai->answered - sizeof ai->answered[0]);
        ai->turns--;
    }
    snprintf(ai->asked[ai->turns], sizeof ai->asked[0], "%s", question);
    strcpy(ai->answered[ai->turns++], answer);
    snprintf(out, size, "%s", answer);
    ok = 1;
done:
    if (fd >= 0) close(fd);
    free(body.s);
    free(reply.s);
    return ok;
}
#endif
