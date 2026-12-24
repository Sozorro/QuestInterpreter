
#ifndef SAVE_H
#define SAVE_H

#include "game.h"
#include "quest_state.h"

int game_save(const char *filename, const game_state *game, const quest_list *quests);
int game_load(const char *filename, game_state *game, quest_list *quests);

#endif
