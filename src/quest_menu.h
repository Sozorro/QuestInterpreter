#ifndef QUEST_MENU_H
#define QUEST_MENU_H

#include <stdio.h>

#include "quest_state.h"

typedef int (*quest_match_fn)(const quest_progress *quest, const void *ctx);

void quest_menu_print(FILE *output, const quest_list *list);
void quest_menu_print_status(FILE *output, const quest_list *list, quest_status status);
void quest_menu_print_active(FILE *output, const quest_list *list);
void quest_menu_print_details(FILE *output, const quest_progress *quest, const game_state *game);
int quest_menu_count_matching(const quest_list *list, quest_match_fn match, const void *ctx);
quest_progress *quest_menu_quest_at_matching(quest_list *list, quest_match_fn match, const void *ctx, int n);
void quest_menu_print_indexed(FILE *output, const quest_list *list, quest_match_fn match, const void *ctx);


#endif