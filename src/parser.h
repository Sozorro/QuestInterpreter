#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>
#include "scan.h"

typedef struct ast_token {
    tok_kind kind;
    int line;
    char *text;
    struct ast_token *next;
} ast_token;

typedef struct ast_section {
    char *name;
    int line;
    ast_token *tokens;
    ast_token *tokens_tail;
    struct ast_section *next;
} ast_section;

typedef struct ast_quest {
    int line;
    ast_section *sections;
    ast_section *sections_tail;
    struct ast_quest *next;
} ast_quest;

typedef struct ast_file {
    ast_quest *quests;
    ast_quest *quests_tail;
    ast_section *monsters;
    ast_section *items;
} ast_file;

ast_file *parser_parse(const char *text, int *errors);

void parser_free(ast_file *file);

#endif