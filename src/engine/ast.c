#include <stdlib.h>

#include "ast.h"

static void free_section(ast_section *section) {
    while (section != NULL) {
        ast_section *next_section = section->next;
        ast_token *item = section->tokens;

        while (item != NULL) {
            ast_token *next_item = item->next;
            free(item->text);
            free(item);
            item = next_item;
        }

        free(section->name);
        free(section);
        section = next_section;
    }
}

void ast_file_free(ast_file *file) {
    if (file == NULL) {
        return;
    }

    ast_quest *quest = file->quests;

    while (quest != NULL) {
        ast_quest *next_quest = quest->next;
        free_section(quest->sections);
        free(quest);
        quest = next_quest;
    }

    free_section(file->monsters);
    free_section(file->items);
    free(file);
}   