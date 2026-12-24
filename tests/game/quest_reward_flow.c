
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "game.h"
#include "game_actions.h"
#include "quest_state.h"

static game_input_result read_test_choice(void *context, const char *prompt, int *value) {
    (void)context;
    (void)prompt;
    (void)value;

    return GAME_INPUT_EOF;
}

int main(void) {
    game_state game;
    quest_list quests;
    game_actions actions;

    game_init(&game);
    quest_list_init(&quests);

    assert(quest_add(&quests, "Крысы", 2));

    quest_progress *quest = quest_find(&quests, "Крысы");
    assert(quest != NULL);

    quest->reward.experience = 150;

    quest_reward_item *item = calloc(1, sizeof(*item));
    assert(item != NULL);

    item->name = malloc(sizeof("Зелье"));
    assert(item->name != NULL);
    strcpy(item->name, "Зелье");
    item->count = 2;

    quest->reward.items = item;
    quest->reward.items_tail = item;

    assert(quest_start(&quests, "Крысы"));
    assert(quest_advance(&quests, "Крысы", 2));

    game_actions_init(&actions, &game, &quests, read_test_choice, NULL);

    assert(game_complete_reward(&actions, "Крысы"));
    assert(quest->status == QUEST_COMPLETED);
    assert(game.level == 2);
    assert(game.experience == 70);
    assert(game_get_item(&game, "Зелье") == 2);

    assert(!game_complete_reward(&actions, "Крысы"));

    game_free(&game);
    quest_list_free(&quests);

    return 0;
}
