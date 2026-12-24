#ifndef QUEST_REWARD_H
#define QUEST_REWARD_H

#include "game.h"
#include "parser.h"

struct quest_list;

typedef struct quest_reward_item {
    char *name;
    int count;
    struct quest_reward_item *next;
} quest_reward_item;

typedef struct {
    int experience;
    quest_reward_item *items;
    quest_reward_item *items_tail;
} quest_reward;

void quest_reward_init(quest_reward *reward);
void quest_reward_free(quest_reward *reward);
int quest_reward_parse(quest_reward *reward, const ast_section *section, int *errors);
int quest_reward_apply(const quest_reward *reward, game_state *game, const struct quest_list *catalog);

#endif