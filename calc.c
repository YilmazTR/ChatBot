/* A small recursive-descent calculator: + - * / ^, brackets, percentages and word operators. */
#include "chatbot.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

typedef struct {
    const char *p;
    Lang lang;
    int ops, depth, bad, div_zero;
} Parser;

static double sum(Parser *s);

static void space(Parser *s) { while (*s->p == ' ' || *s->p == '\t') s->p++; }

/* Accept one of several spellings, separated by '|'. */
static int accept(Parser *s, const char *choices) {
    space(s);
    while (*choices) {
        size_t n = strcspn(choices, "|");
        int word = isalpha((unsigned char)choices[0]);
        size_t i = 0;
        while (i < n && s->p[i] && tolower((unsigned char)s->p[i]) == tolower((unsigned char)choices[i])) i++;
        if (i == n && !(word && n > 1 && isalpha((unsigned char)s->p[n]))) { s->p += n; return 1; }
        choices += n + (choices[n] == '|');
    }
    return 0;
}

static int digit(char c) { return c >= '0' && c <= '9'; }

static double number(Parser *s) {
    char point = s->lang == LANG_TR ? ',' : '.', group = s->lang == LANG_TR ? '.' : ',';
    double v = 0, scale = 1;
    if (!digit(*s->p)) { s->bad = 1; return 0; }
    for (;;) {
        if (digit(*s->p)) v = v * 10 + (*s->p++ - '0');
        else if (*s->p == group && digit(s->p[1]) && digit(s->p[2]) && digit(s->p[3]) && !digit(s->p[4])) s->p++;
        else break;
    }
    /* Either mark is accepted as a decimal point when it cannot be a thousands mark. */
    if ((*s->p == point || *s->p == group) && digit(s->p[1]))
        for (s->p++; digit(*s->p); s->p++) v += (*s->p - '0') * (scale /= 10);
    return v;
}

static double atom(Parser *s) {
    double v;
    if (++s->depth > 50) { s->bad = 1; return 0; }
    if (accept(s, "-")) v = -atom(s);
    else {
        if (accept(s, "(")) {
            v = sum(s);
            if (!accept(s, ")")) s->bad = 1;
        } else v = number(s);
        if (!s->bad && accept(s, "^")) { s->ops++; v = pow(v, atom(s)); }
    }
    s->depth--;
    return v;
}

static double factor(Parser *s) {
    double v = atom(s);
    if (!s->bad && accept(s, "%")) {
        v /= 100;
        if (accept(s, "of")) { s->ops++; v *= atom(s); }
    }
    return v;
}

static double product(Parser *s) {
    double v = factor(s);
    while (!s->bad) {
        if (accept(s, "*|x|×|times|multiplied by|çarpı|carpi")) { s->ops++; v *= factor(s); }
        else if (accept(s, "/|÷|divided by|bölü|bolu")) {
            double d = factor(s);
            s->ops++;
            if (d == 0) s->div_zero = 1; else v /= d;
        } else break;
    }
    return v;
}

static double sum(Parser *s) {
    double v = product(s);
    while (!s->bad) {
        if (accept(s, "+|plus|artı|arti")) { s->ops++; v += product(s); }
        else if (accept(s, "-|minus|eksi")) { s->ops++; v -= product(s); }
        else break;
    }
    return v;
}

static int looks_like_date(const char *p) {
    int n = 0, marks = 0;
    for (; digit(*p) || *p == '-' || *p == '/'; p++, n++) marks += !digit(*p);
    return marks == 2 && n >= 8 && n <= 10;
}

/* Find a sum that runs to the end of the message, such as "What is (2 + 3) * 4?" */
CalcResult calc_find(const char *input, Lang lang, double *value) {
    for (const char *p = input; *p; p++) {
        unsigned char before = p == input ? ' ' : (unsigned char)p[-1];
        if (!digit(*p) && *p != '(' && *p != '-') continue;
        if (before != ' ' && before != ':' && before != '=') continue;
        if (looks_like_date(p)) return CALC_NONE;
        Parser s = { p, lang, 0, 0, 0, 0 };
        double v = sum(&s);
        char rest[TEXT];
        if (s.bad || !s.ops) continue;
        text_normalise(s.p, rest, sizeof rest);
        if (strcmp(rest, " ") && strcmp(rest, " please ") && strcmp(rest, " kac ") && strcmp(rest, " eder ")
            && strcmp(rest, " kac eder ") && strcmp(rest, " ne eder ")) continue;
        if (s.div_zero) return CALC_DIV_ZERO;
        if (!isfinite(v)) return CALC_TOO_BIG;
        *value = v;
        return CALC_OK;
    }
    return CALC_NONE;
}
