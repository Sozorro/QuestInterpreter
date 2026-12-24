#ifndef QUEST_LOADER_H
#define QUEST_LOADER_H

#include "parser.h"
#include "quest_state.h"

int quest_load_from_ast(quest_list *list, const ast_file *file);

#endif