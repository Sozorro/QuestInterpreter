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
    game.gold = 120;
    game.initiative = 7;
    game.luck = 4;

    assert(game_add_item(&game, "Ключ", 2, ITEM_MISC, 5, 0, 0, 0, 0, 0));
    assert(game_add_item(&game, "Меч героя", 1, ITEM_WEAPON, 50, 3, 80, 15, 0, 0));
    assert(game_add_item(&game, "Кольчуга", 1, ITEM_ARMOR, 35, 2, 60, 0, 6, 0));
    assert(game_add_item(&game, "Зелье", 3, ITEM_POTION, 12, 0, 0, 0, 0, 25));

    assert(game_equip_weapon(&game, "Меч героя"));
    assert(game_equip_armor(&game, "Кольчуга"));

    assert(quest_add(&quests, "Крысы", 20));
    assert(quest_add(&quests, "Ключ", 1));

    quest_progress *rats = quest_find(&quests, "Крысы");
    assert(rats != NULL);
    rats->reward.experience = 150;

    quest_progress *key = quest_find(&quests, "Ключ");
    assert(key != NULL);
    key->reward.experience = 25;

    quest_reward_item *reward_item = calloc(1, sizeof(*reward_item));
    assert(reward_item != NULL);
    reward_item->name = malloc(sizeof("Зелье"));
    assert(reward_item->name != NULL);
    strcpy(reward_item->name, "Зелье");
    reward_item->count = 3;
    key->reward.items = reward_item;
    key->reward.items_tail = reward_item;

    assert(quest_start(&quests, "Крысы"));
    assert(quest_start(&quests, "Ключ"));
    assert(quest_advance(&quests, "Крысы", 7));

    assert(game_save("tests/game/.save_test", &game, &quests));
    assert(game_load("tests/game/.save_test", &loaded_game, &loaded_quests));

    assert(loaded_game.level == 3);
    assert(loaded_game.experience == 50);
    assert(loaded_game.health == 75);
    assert(loaded_game.max_health == 120);
    assert(loaded_game.attack == 8);
    assert(loaded_game.defense == 5);
    assert(loaded_game.gold == 120);
    assert(loaded_game.initiative == 7);
    assert(loaded_game.luck == 4);

    assert(game_get_item(&loaded_game, "Ключ") == 2);
    assert(game_get_item(&loaded_game, "Меч героя") == 1);
    assert(game_get_item(&loaded_game, "Кольчуга") == 1);
    assert(game_get_item(&loaded_game, "Зелье") == 3);

    assert(loaded_game.equipped_weapon != NULL);
    assert(strcmp(loaded_game.equipped_weapon, "Меч героя") == 0);
    assert(loaded_game.equipped_armor != NULL);
    assert(strcmp(loaded_game.equipped_armor, "Кольчуга") == 0);
    assert(game_effective_attack(&loaded_game) == 23);
    assert(game_effective_defense(&loaded_game) == 11);

    const game_item *sword = game_find_item(&loaded_game, "Меч героя");
    assert(sword != NULL);
    assert(sword->kind == ITEM_WEAPON);
    assert(sword->attack == 15);
    assert(sword->durability == 80);
    assert(sword->required_level == 3);

    const game_item *armor = game_find_item(&loaded_game, "Кольчуга");
    assert(armor != NULL);
    assert(armor->kind == ITEM_ARMOR);
    assert(armor->defense == 6);

    const game_item *potion = game_find_item(&loaded_game, "Зелье");
    assert(potion != NULL);
    assert(potion->kind == ITEM_POTION);
    assert(potion->heal == 25);

    rats = quest_find(&loaded_quests, "Крысы");
    key = quest_find(&loaded_quests, "Ключ");
    assert(rats != NULL);
    assert(key != NULL);
    assert(rats->progress == 7);
    assert(rats->target == 20);
    assert(rats->status == QUEST_ACTIVE);
    assert(key->status == QUEST_ACTIVE);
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
