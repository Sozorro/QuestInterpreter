#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_actions.h"

typedef struct {
    const char **lines;
    int index;
} input_data;

static int test_read_line(void *context, char *buffer, size_t size) {
    input_data *input = context;

    if (input->lines[input->index] == NULL) {
        return 0;
    }

    snprintf(buffer, size, "%s", input->lines[input->index]);
    input->index++;
    return 1;
}

static int add_reward_item(quest_reward *reward, const char *name, int count) {
    quest_reward_item *item = calloc(1, sizeof(*item));

    if (item == NULL) {
        return 0;
    }

    item->name = malloc(strlen(name) + 1);

    if (item->name == NULL) {
        free(item);
        return 0;
    }

    strcpy(item->name, name);
    item->count = count;

    if (reward->items_tail == NULL) {
        reward->items = item;
    } else {
        reward->items_tail->next = item;
    }

    reward->items_tail = item;
    return 1;
}

int main(void) {
    game_state game;
    quest_list quests;
    game_actions actions;
    quest_progress *quest;
    const char *fight_lines[] = {"1", "1", NULL};
    const char *guess_lines[] = {"7", NULL};
    const char *search_lines[] = {"1", "0", NULL};
    input_data input;

    game_init(&game);
    quest_list_init(&quests);

    assert(quest_add(&quests, "Крысы", 2));
    quest = quest_find(&quests, "Крысы");
    quest->reward.experience = 100;
    assert(quest_set_actions(quest, QUEST_ACTION_FIGHT));
    assert(quest_start(&quests, "Крысы"));

    input.lines = fight_lines;
    input.index = 0;

    game_actions_init(&actions, &game, &quests, test_read_line, &input);

    assert(game_fight(&actions, "Крыса", 2, 0));
    assert(quest->progress == 2);
    assert(quest->status == QUEST_COMPLETED);
    assert(game.experience == 0);
    assert(game.level == 2);

    assert(quest_add(&quests, "Число", 1));
    quest = quest_find(&quests, "Число");
    quest->reward.experience = 50;
    assert(quest_set_actions(quest, QUEST_ACTION_GUESS));
    assert(quest_start(&quests, "Число"));

    input.lines = guess_lines;
    input.index = 0;

    assert(game_guess(&actions, 7));
    assert(quest->progress == 1);
    assert(quest->status == QUEST_COMPLETED);
    assert(game.experience == 50);

    assert(quest_add(&quests, "Поиск", 1));
    quest = quest_find(&quests, "Поиск");
    quest->reward.experience = 50;
    assert(add_reward_item(&quest->reward, "Награда", 1));
    assert(quest_set_actions(quest, QUEST_ACTION_SEARCH));
    assert(quest_start(&quests, "Поиск"));

    input.lines = search_lines;
    input.index = 0;

    assert(game_search(&actions, "Ключ", 2));
    assert(game_get_item(&game, "Ключ") == 1);
    assert(quest->progress == 1);
    assert(quest->status == QUEST_COMPLETED);
    assert(game.experience == 100);
    assert(game.level == 2);
    assert(game_get_item(&game, "Награда") == 1);

    quest_list_free(&quests);
    game_free(&game);

    return 0;
}