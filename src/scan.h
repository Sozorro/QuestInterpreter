#ifndef SCAN_H
#define SCAN_H

#define SCAN_POOL_MAX 1024

typedef enum {
    TOK_ERROR,
    TOK_INT,
    TOK_STR,
    TOK_IDENT,
    TOK_VAR,
    TOK_OP,
    TOK_LPAREN, TOK_RPAREN,
    TOK_LBRACK, TOK_RBRACK,
    TOK_COLON,
    TOK_EOL,
    TOK_EOF
} tok_kind;

typedef struct {
    tok_kind kind;
    int line;
    const char *str;
} token;

void scan_init(const char *text);
token scan_next(void);
void scan_free(void);

#endif