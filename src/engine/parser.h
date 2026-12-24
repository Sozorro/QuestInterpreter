#ifndef PARSER_H
#define PARSER_H

#include "ast.h"

ast_file *parser_parse(const char *text, int *errors);

#endif