#ifndef GAME_ACTIONS_H
#define GAME_ACTIONS_H

#include <stdio.h>

#include "game.h"
#include "quest_state.h"

typedef enum {
    GAME_INPUT_EOF = -2,
    GAME_INPUT_INVALID = -1,
    GAME_INPUT_EXIT = 0,
    GAME_INPUT_VALUE = 1
} game_input_result;

typedef game_input_result (*game_read_choice)(
    void *context,
    const char *prompt,
    int *value
);

typedef struct {
    game_state *game;
    quest_list *quests;
    game_read_choice read_choice;
    void *context;
} game_actions;

void game_actions_init(
    game_actions *actions,
    game_state *game,
    quest_list *quests,
    game_read_choice read_choice,
    void *context
);

int game_fight(game_actions *actions, const char *enemy_name, int target, int enemy_attack);
int game_search(game_actions *actions, const char *item_name, int target);
int game_guess(game_actions *actions, int answer);
int game_complete(game_actions *actions, const char *quest_name, int experience);
int game_complete_reward(game_actions *actions, const char *quest_name);
void game_actions_print(FILE *output, const game_actions *actions);

#endif