#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_actions.h"

typedef struct {
    const char **lines;
    int index;
} input_data;

static game_input_result test_read_choice(void *context, const char *prompt, int *value) {
    input_data *input = context;
    const char *line;
    char *end;
    long parsed;

    (void)prompt;

    if (input == NULL || value == NULL ||
        input->lines == NULL ||
        input->lines[input->index] == NULL) {
        return GAME_INPUT_EOF;
    }

    line = input->lines[input->index++];

    if (strcmp(line, "e") == 0 || strcmp(line, "exit") == 0) {
        return GAME_INPUT_EXIT;
    }

    parsed = strtol(line, &end, 10);

    if (end == line || *end != '\0') {
        return GAME_INPUT_INVALID;
    }

    *value = (int)parsed;
    return GAME_INPUT_VALUE;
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
    input_data input;

    const char *fight_lines[] = {
        "1", "1", "1", "1", NULL
    };

    const char *guess_lines[] = {
        "0", "6", "2", "5", NULL
    };

    const char *guess_exit_lines[] = {
        "e", NULL
    };

    const char *search_lines[] = {
        "1", "0", NULL
    };

    game_init(&game);
    quest_list_init(&quests);

    game.attack = 10;
    game.defense = 0;

    game_actions_init(&actions, &game, &quests, test_read_choice, &input);

    /* Два настоящих боя с монстром из каталога. */
    assert(quest_add_monster(&quests, "Крыса", 20, 1, 0, 5));
    assert(quest_add(&quests, "Крысы", 2));

    quest = quest_find(&quests, "Крысы");
    quest->reward.experience = 100;

    assert(quest_add_action_requirement(quest, QUEST_ACTION_FIGHT, "Крыса", 2));
    assert(quest_start(&quests, "Крысы"));

    input.lines = fight_lines;
    input.index = 0;

    assert(game_fight(&actions, "Крыса"));
    assert(quest->progress == 1);
    assert(quest->status == QUEST_ACTIVE);

    assert(game_fight(&actions, "Крыса"));

    assert(quest->progress == 2);
    assert(quest->status == QUEST_COMPLETED);
    assert(game.experience == 30);
    assert(game.level == 2);

    /* Несуществующий монстр не должен запускать бой. */
    assert(!game_fight(&actions, "Дракон"));

    /* Угадывание засчитывается только для заданного ответа. */
    assert(quest_add(&quests, "Число", 1));

    quest = quest_find(&quests, "Число");
    quest->reward.experience = 50;

    assert(quest_add_action_requirement(quest, QUEST_ACTION_GUESS, "5", 1));
    assert(quest_start(&quests, "Число"));

    input.lines = guess_lines;
    input.index = 0;

    assert(game_guess(&actions, 5));

    assert(quest->progress == 1);
    assert(quest->status == QUEST_COMPLETED);
    assert(game.experience == 80);

    /* Выход из угадывания не должен засчитывать прогресс. */
    assert(quest_add(&quests, "Отмена", 1));

    quest = quest_find(&quests, "Отмена");

    assert(quest_add_action_requirement(quest, QUEST_ACTION_GUESS, "3", 1));
    assert(quest_start(&quests, "Отмена"));

    input.lines = guess_exit_lines;
    input.index = 0;

    assert(!game_guess(&actions, 3));

    assert(quest->progress == 0);
    assert(quest->status == QUEST_ACTIVE);

    /* Проверка поиска предметов и награды. */
    assert(quest_add(&quests, "Поиск", 1));

    quest = quest_find(&quests, "Поиск");
    quest->reward.experience = 50;

    assert(add_reward_item(&quest->reward, "Награда", 1));
    assert(quest_add_action_requirement(quest, QUEST_ACTION_SEARCH, "Ключ", 1));
    assert(quest_start(&quests, "Поиск"));

    input.lines = search_lines;
    input.index = 0;

    assert(game_search(&actions, "Ключ", 2));

    assert(game_get_item(&game, "Ключ") == 1);
    assert(quest->progress == 1);
    assert(quest->status == QUEST_COMPLETED);
    assert(game.experience == 20);
    assert(game.level == 3);
    assert(game_get_item(&game, "Награда") == 1);

    quest_list_free(&quests);
    game_free(&game);

    return 0;
}