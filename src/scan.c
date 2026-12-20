#include "scan.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>


static char *pool[SCAN_POOL_MAX];
static int pool_count;

static const char MSG_UNCLOSED[] = "незакрытая строка";
static const char MSG_BADCHAR[] = "недопустимый символ";
static const char MSG_NOVAR[] = "$ без имени";
static const char MSG_POOL[] = "пул строк переполнен";


static char *dupstr(const char *s) {
    size_t n = strlen(s) + 1;
    char* p = malloc(n);
    if (p == NULL) {
        return NULL;
    }
    memcpy(p, s, n);
    return p;
}

static const char *pool_intern(const char *s) {
    for (int i = 0; i < pool_count; i++) {
        if (strcmp(pool[i], s) == 0) {
            return pool[i];
        }
    }
    if (pool_count >= SCAN_POOL_MAX) {
        return NULL;
    }
    char *copy = dupstr(s);
    if (copy == NULL) {
        return NULL;
    }
    pool[pool_count] = copy;
    pool_count++;

    return copy;
}

static const char *buf;
static size_t buf_len;
static int pos, line_no;

static int here(void) {
    if (buf == NULL || (size_t)pos >= buf_len) {
        return 0;
    }
    return (unsigned char)buf[pos];
}

static int nxt(void) {
    if (buf == NULL || (size_t)(pos + 1) >= buf_len) {
        return 0;
    }
    return (unsigned char)buf[pos + 1];
}


static const char *word(int from, int to) {
    size_t len = (size_t)(to - from);
    char *temp = malloc(len + 1);
    if (temp == NULL) {
        return NULL;
    }
    memcpy(temp, buf + from, len);
    temp[len] = '\0';
    const char *result = pool_intern(temp);
    free(temp);
    return result;
}

static token error_tok(const char *message, int line) {
    token t = {0};
    t.kind = TOK_ERROR;
    t.line = line;
    t.str = pool_intern(message);
    return t;
}

static token str_tok(void) {
    int start_line = line_no;
    pos++;

    int start = pos;
    while (here() != 0 && here() != '\n' && here() != '"') {
        pos++;
    }
    if (here() != '"') {
        return error_tok(MSG_UNCLOSED, start_line);
    }
    const char *value = word(start, pos);
    pos++;

    if (value == NULL) {
        return error_tok(MSG_POOL, start_line);
    }

    token t = {0};
    t.kind = TOK_STR;
    t.line = start_line;
    t.str = value;

    return t;
}

static token int_tok(void) {
    int start = pos;
    int start_line = line_no;
    while (isdigit(here())) {
        pos++;
    }
    const char *value = word(start, pos);
    if (value == NULL) {
        return error_tok(MSG_POOL, start_line);
    }
    token t = {0};
    t.kind = TOK_INT;
    t.line = start_line;
    t.str = value;
    return t;
}

static int ident_start(int c) {
    return isalpha(c) || c == '_';
}

static int ident_part(int c) {
    return isalnum(c) || c == '_';
}

static token simple_tok(tok_kind kind, const char *text, int line) {
    token t = {0};
    t.kind = kind;
    t.line = line;
    t.str = pool_intern(text);
    if (t.str == NULL) {
        return error_tok(MSG_POOL, line);
    }
    return t;
}

token scan_next(void) {
    while (here() != 0) {
        int c = here();
        if (c == ' ' || c == '\t' || c == '\r') {
            pos++;
            continue;
        }
        if (c == '\n') {
            int current_line = line_no;
            pos++;
            line_no++;
            return simple_tok(TOK_EOL, "\n", current_line);
        }

        if (c == '/' && nxt() == '/') { //комменты
            while (here() != 0 && here() != '\n') {
                pos++;
            }
            continue;
        }

        if (c == '"') {
            return str_tok();
        }
        if (isdigit(c)) {
            return int_tok();
        }

        if (c == '$') {
            int start = pos;
            int current_line = line_no;
            pos++;
            if (!ident_start(here())) {
                return error_tok(MSG_NOVAR, current_line);
            }
            while (ident_part(here())) {
                pos++;
            }
            const char *value = word(start, pos);
            if (value == NULL) {
                return error_tok(MSG_POOL, current_line);
            }
            token t = {0};
            t.kind = TOK_VAR;
            t.line = current_line;
            t.str = value;
            return t;
        }
        
        if (ident_start(c)) {
            int start = pos;
            int current_line = line_no;
            while (ident_part(here())) {
                pos++;
            }
            const char *value = word(start, pos);
            if (value == NULL) {
                return error_tok(MSG_POOL, current_line);
            }
            token t = {0};
            t.kind = TOK_IDENT;
            t.line = current_line;
            t.str = value;
            return t;
        }

        switch (c) {
            case '(':
                pos++;
                return simple_tok(TOK_LPAREN, "(", line_no);
            case ')':
                pos++;
                return simple_tok(TOK_RPAREN, ")", line_no);
            case '[':
                pos++;
                return simple_tok(TOK_LBRACK, "[", line_no);
            case ']':
                pos++;
                return simple_tok(TOK_RBRACK, "]", line_no);
            case ':':
                pos++;
                return simple_tok(TOK_COLON, ":", line_no);
        }

        
        if (strchr("+-*/%=!<>|&", c) != NULL) {
            char op[3] = {0};
            int current_line = line_no;
            op[0] = (char)c;
            pos++;

            if ((c == '=' && here() == '=') ||
                (c == '!' && here() == '=') ||
                (c == '<' && here() == '=') ||
                (c == '>' && here() == '=') ||
                (c == '&' && here() == '&') ||
                (c == '|' && here() == '|')) {
                op[1] = (char)here();
                pos++;
            }

            return simple_tok(TOK_OP, op, current_line);
        }

        int current_line = line_no;
        pos++;
        return error_tok(MSG_BADCHAR, current_line);
    }
    return simple_tok(TOK_EOF, "", line_no);
}

void scan_free(void) {
    for (int i = 0; i < pool_count; i++) {
        free(pool[i]);
        pool[i] = NULL;
    }
    pool_count = 0;
    buf_len = 0;
    buf = NULL;
    pos = 0;
    line_no = 1;
}

void scan_init(const char *text) {
    scan_free();
    buf = text;
    buf_len = (text != NULL ? strlen(text) : 0);
    pos = 0;
    line_no = 1;
}
