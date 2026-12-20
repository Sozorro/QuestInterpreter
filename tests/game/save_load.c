#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "quest_state.h"
#include "save.h"

int main(void) {
    game_state game;
    quest_list quests;
    game_state loaded_game;
    quest_list loaded_quests;

    game_init(&game);
    quest_list_init(&quests);
    game_init(&loaded_game);
    quest_list_init(&loaded_quests);

    game.level = 3;
    game.experience = 50;
    game.health = 75;
    game.max_health = 120;
    game.attack = 8;
    game.defense = 5;

    assert(game_add_item(&game, "Старый ключ", 2, 0, 10));
    assert(game_add_item(&game, "Меч героя", 1, 15, 80));

    assert(quest_add(&quests, "Крысы", 20));
    assert(quest_add(&quests, "Старый ключ", 1));

    quest_progress *rats = quest_find(&quests, "Крысы");
    assert(rats != NULL);

    rats->reward.experience = 150;
    assert(quest_add(&quests, "Ключ", 1));

    quest_progress *key = quest_find(&quests, "Ключ");
    assert(key != NULL);

    key->reward.experience = 25;
    assert(game_add_item(&game, "Старый ключ", 1, 0, 0));

    quest_reward_item *reward_item = calloc(1, sizeof(*reward_item));
    assert(reward_item != NULL);

    reward_item->name = malloc(sizeof("Зелье"));
    assert(reward_item->name != NULL);
    strcpy(reward_item->name, "Зелье");
    reward_item->count = 3;
    key->reward.items = reward_item;
    key->reward.items_tail = reward_item;

    assert(quest_start(&quests, "Крысы"));
    assert(quest_advance(&quests, "Крысы", 7));
    assert(quest_cancel(&quests, "Крысы"));

    assert(game_save("tests/game/.save_test", &game, &quests));
    assert(game_load("tests/game/.save_test", &loaded_game, &loaded_quests));

    assert(loaded_game.level == 3);
    assert(loaded_game.experience == 50);
    assert(loaded_game.health == 75);
    assert(loaded_game.max_health == 120);
    assert(loaded_game.attack == 8);
    assert(loaded_game.defense == 5);

    assert(game_get_item(&loaded_game, "Старый ключ") == 3);
    assert(game_get_item(&loaded_game, "Меч героя") == 1);

    rats = quest_find(&loaded_quests, "Крысы");
    key = quest_find(&loaded_quests, "Ключ");

    assert(rats != NULL);
    assert(key != NULL);
    assert(rats->progress == 7);
    assert(rats->target == 20);
    assert(rats->status == QUEST_CANCELLED);
    assert(rats->reward.experience == 150);
    assert(key->reward.experience == 25);
    assert(key->reward.items != NULL);
    assert(key->reward.items->count == 3);

    game_free(&game);
    quest_list_free(&quests);
    game_free(&loaded_game);
    quest_list_free(&loaded_quests);

    remove("tests/game/.save_test");

    return 0;
}