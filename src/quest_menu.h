#ifndef QUEST_MENU_H
#define QUEST_MENU_H

#include <stdio.h>

#include "quest_state.h"

void quest_menu_print(FILE *output, const quest_list *list);
void quest_menu_print_status(FILE *output, const quest_list *list, quest_status status);
void quest_menu_print_active(FILE *output, const quest_list *list);

#endif