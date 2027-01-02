#include "chatbot.h"
#include <ctype.h>
#include <string.h>

/* Map a two-byte Turkish letter to plain ASCII, so "sifre" matches "şifre". */
static char fold(unsigned char a, unsigned char b) {
    if (a == 0xC3) switch (b) {
        case 0xA7: case 0x87: return 'c';
        case 0xB6: case 0x96: return 'o';
        case 0xBC: case 0x9C: case 0xBB: case 0x9B: return 'u';
        case 0xA2: case 0x82: return 'a';
        case 0xAE: case 0x8E: return 'i';
    }
    if (a == 0xC4) switch (b) {
        case 0x9F: case 0x9E: return 'g';
        case 0xB1: case 0xB0: return 'i';
    }
    if (a == 0xC5 && (b == 0x9F || b == 0x9E)) return 's';
    return 0;
}

/* Lower-case, drop punctuation and surround with spaces so whole words can be matched. */
void text_normalise(const char *in, char *out, size_t size) {
    const unsigned char *p = (const unsigned char *)in;
    size_t n = 0;
    out[n++] = ' ';
    while (*p && n + 2 < size) {
        char f;
        if (p[0] == 0xE2 && p[1] == 0x80 && p[2]) { /* curly quotes and dashes */
            if (p[2] != 0x98 && p[2] != 0x99 && out[n - 1] != ' ') out[n++] = ' ';
            p += 3;
        } else if (p[1] && (f = fold(p[0], p[1]))) {
            out[n++] = f;
            p += 2;
        } else {
            if (isalnum(*p) && *p < 128) out[n++] = (char)tolower(*p);
            else if (*p >= 128) out[n++] = (char)*p;
            else if (*p != '\'' && out[n - 1] != ' ') out[n++] = ' ';
            p++;
        }
    }
    if (out[n - 1] != ' ') out[n++] = ' ';
    out[n] = '\0';
}

void text_trim(char *s) {
    size_t start = strspn(s, " \t\r\n"), n;
    memmove(s, s + start, strlen(s + start) + 1);
    n = strlen(s);
    while (n && strchr(" \t\r\n", s[n - 1])) s[--n] = '\0';
}

/* Edit distance, counting two swapped neighbours as one mistake. */
static int distance(const char *a, const char *b) {
    enum { W = 32 };
    int d[W][W];
    int la = (int)strlen(a), lb = (int)strlen(b);
    if (la >= W || lb >= W) return W;
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++)
        for (int j = 1; j <= lb; j++) {
            int best = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
            if (d[i - 1][j] + 1 < best) best = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < best) best = d[i][j - 1] + 1;
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] && d[i - 2][j - 2] + 1 < best)
                best = d[i - 2][j - 2] + 1;
            d[i][j] = best;
        }
    return d[la][lb];
}

int text_word_match(const char *word, const char *key) {
    size_t n = strlen(key);
    if (!strcmp(word, key)) return 100;
    if (n >= 5 && !strncmp(word, key, n)) return 90; /* passwords, parolamı */
    if (n < 5 || word[0] != key[0]) return 0;
    return distance(word, key) <= (n >= 8 ? 2 : 1) ? 75 : 0;
}
