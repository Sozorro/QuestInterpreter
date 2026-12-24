#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game.h"
#include "quest_state.h"
#include "save.h"

static void test_potion(void) {
    game_state game;
    game_init(&game);

    assert(game_add_item(&game, "Лечение", 2, ITEM_POTION, 10, 0, 0, 0, 0, 40));
    assert(game_add_item(&game, "Яд", 1, ITEM_POTION, 5, 0, 0, 0, 0, -25));

    game.health = 50;
    assert(game_use_potion(&game, "Лечение"));
    assert(game.health == 90);
    assert(game_get_item(&game, "Лечение") == 1);

    assert(game_use_potion(&game, "Лечение"));
    assert(game.health == 100);
    assert(game_get_item(&game, "Лечение") == 0);

    assert(!game_use_potion(&game, "Лечение"));

    game.health = 30;
    assert(game_use_potion(&game, "Яд"));
    assert(game.health == 5);
    assert(game_get_item(&game, "Яд") == 0);

    assert(!game_use_potion(&game, "Меч"));
    assert(game_add_item(&game, "Меч", 1, ITEM_WEAPON, 10, 1, 5, 3, 0, 0));
    assert(!game_use_potion(&game, "Меч"));

    /* стак зелий с одинаковым именем */
    assert(game_add_item(&game, "Малое", 2, ITEM_POTION, 3, 0, 0, 0, 0, 10));
    assert(game_add_item(&game, "Малое", 3, ITEM_POTION, 3, 0, 0, 0, 0, 10));
    assert(game_get_item(&game, "Малое") == 5);

    game.health = 95;
    assert(game_use_potion(&game, "Малое"));
    assert(game.health == 100);
    assert(game_get_item(&game, "Малое") == 4);

    game_free(&game);
}

static void test_equip_and_stats(void) {
    game_state game;
    game_init(&game);

    game.level = 1;
    game.attack = 2;
    game.defense = 1;

    assert(game_add_item(&game, "Деревянный меч", 1, ITEM_WEAPON, 5, 1, 10, 4, 0, 0));
    assert(game_add_item(&game, "Стальной меч", 1, ITEM_WEAPON, 40, 3, 50, 12, 0, 0));
    assert(game_add_item(&game, "Кожа", 1, ITEM_ARMOR, 20, 1, 15, 0, 3, 0));
    assert(game_add_item(&game, "Латный", 1, ITEM_ARMOR, 80, 4, 40, 0, 8, 0));
    assert(game_add_item(&game, "Ключ", 1, ITEM_MISC, 1, 0, 0, 0, 0, 0));

    assert(game_effective_attack(&game) == 2);
    assert(game_effective_defense(&game) == 1);

    assert(!game_equip_weapon(&game, "Ключ"));
    assert(!game_equip_armor(&game, "Ключ"));
    assert(!game_equip_weapon(&game, "Нет такого"));

    assert(!game_equip_weapon(&game, "Стальной меч"));
    assert(game.equipped_weapon == NULL);

    assert(game_equip_weapon(&game, "Деревянный меч"));
    assert(game.equipped_weapon != NULL);
    assert(strcmp(game.equipped_weapon, "Деревянный меч") == 0);
    assert(game_effective_attack(&game) == 6);

    assert(game_equip_armor(&game, "Кожа"));
    assert(game_effective_defense(&game) == 4);

    assert(!game_equip_armor(&game, "Латный"));
    assert(strcmp(game.equipped_armor, "Кожа") == 0);

    game.level = 4;
    assert(game_equip_weapon(&game, "Стальной меч"));
    assert(strcmp(game.equipped_weapon, "Стальной меч") == 0);
    assert(game_effective_attack(&game) == 14);

    assert(game_equip_armor(&game, "Латный"));
    assert(game_effective_defense(&game) == 9);

    assert(game_unequip_weapon(&game));
    assert(game.equipped_weapon == NULL);
    assert(game_effective_attack(&game) == 2);

    assert(game_unequip_armor(&game));
    assert(game.equipped_armor == NULL);
    assert(game_effective_defense(&game) == 1);

    game_free(&game);
}

static void test_broken_and_zero_durability(void) {
    game_state game;
    game_init(&game);

    game.level = 2;
    assert(game_add_item(&game, "Хлам", 1, ITEM_WEAPON, 1, 1, 0, 5, 0, 0));
    assert(!game_equip_weapon(&game, "Хлам"));

    assert(game_add_item(&game, "Хрупкий", 1, ITEM_WEAPON, 1, 1, 1, 5, 0, 0));
    assert(game_equip_weapon(&game, "Хрупкий"));
    assert(game_effective_attack(&game) == 6);

    srand(1);
    int broke = 0;
    for (int i = 0; i < 40; i++) {
        game_wear_equipment(&game, 1, 0);
        if (game.equipped_weapon == NULL) {
            broke = 1;
            break;
        }
    }

    assert(broke);
    assert(game_get_item(&game, "Хрупкий") == 0);
    assert(game_effective_attack(&game) == 1);

    game_free(&game);
}

static void test_wear_chance(void) {
    game_state game;
    game_init(&game);

    game.level = 1;
    assert(game_add_item(&game, "Меч", 1, ITEM_WEAPON, 10, 1, 100, 3, 0, 0));
    assert(game_add_item(&game, "Щит", 1, ITEM_ARMOR, 10, 1, 100, 0, 2, 0));
    assert(game_equip_weapon(&game, "Меч"));
    assert(game_equip_armor(&game, "Щит"));

    const game_item *w = game_find_item(&game, "Меч");
    const game_item *a = game_find_item(&game, "Щит");
    assert(w != NULL && a != NULL);
    int w0 = w->durability;
    int a0 = a->durability;

    srand(42);
    for (int i = 0; i < 30; i++) {
        game_wear_equipment(&game, 1, 1);
    }

    w = game_find_item(&game, "Меч");
    a = game_find_item(&game, "Щит");
    assert(w != NULL && a != NULL);
    assert(w->durability < w0);
    assert(a->durability < a0);
    assert(w->durability > 0);
    assert(a->durability > 0);

    game_free(&game);
}

static void test_save_equipment(void) {
    game_state game;
    quest_list quests;
    game_state loaded;
    quest_list loaded_quests;

    game_init(&game);
    quest_list_init(&quests);
    game_init(&loaded);
    quest_list_init(&loaded_quests);

    game.level = 3;
    game.attack = 5;
    game.defense = 2;

    assert(game_add_item(&game, "Меч", 1, ITEM_WEAPON, 30, 2, 40, 10, 0, 0));
    assert(game_add_item(&game, "Доспех", 1, ITEM_ARMOR, 25, 2, 35, 0, 4, 0));
    assert(game_add_item(&game, "Зелье", 3, ITEM_POTION, 8, 0, 0, 0, 0, 25));
    assert(game_equip_weapon(&game, "Меч"));
    assert(game_equip_armor(&game, "Доспех"));

    assert(quest_add(&quests, "Тест", 1));

    assert(game_save("tests/game/.equip_save", &game, &quests));
    assert(game_load("tests/game/.equip_save", &loaded, &loaded_quests));

    assert(loaded.level == 3);
    assert(loaded.equipped_weapon != NULL);
    assert(strcmp(loaded.equipped_weapon, "Меч") == 0);
    assert(loaded.equipped_armor != NULL);
    assert(strcmp(loaded.equipped_armor, "Доспех") == 0);
    assert(game_get_item(&loaded, "Зелье") == 3);
    assert(game_effective_attack(&loaded) == 15);
    assert(game_effective_defense(&loaded) == 6);

    const game_item *sword = game_find_item(&loaded, "Меч");
    assert(sword != NULL);
    assert(sword->kind == ITEM_WEAPON);
    assert(sword->attack == 10);
    assert(sword->durability == 40);

    game_free(&game);
    quest_list_free(&quests);
    game_free(&loaded);
    quest_list_free(&loaded_quests);
    remove("tests/game/.equip_save");
}


static void test_gold_buy_sell(void) {
    game_state game;
    quest_list quests;

    game_init(&game);
    quest_list_init(&quests);

    assert(game.gold == 50);
    assert(game_add_gold(&game, 30));
    assert(game.gold == 80);
    assert(!game_spend_gold(&game, 100));
    assert(game.gold == 80);
    assert(game_spend_gold(&game, 20));
    assert(game.gold == 60);

    assert(quest_add_item(&quests, "Меч", ITEM_WEAPON, 25, 1, 10, 5, 0, 0));
    assert(quest_add_item(&quests, "Зелье", ITEM_POTION, 10, 0, 0, 0, 0, 20));

    const quest_item *sword = quest_find_item(&quests, "Меч");
    assert(sword != NULL);
    assert(game_spend_gold(&game, sword->price));
    assert(game_add_item(&game, sword->name, 1, sword->kind, sword->price,
                         sword->required_level, sword->durability,
                         sword->attack, sword->defense, sword->heal));
    assert(game.gold == 35);
    assert(game_get_item(&game, "Меч") == 1);

    /* продажа за половину */
    assert(game_remove_item(&game, "Меч", 1));
    assert(game_add_gold(&game, sword->price / 2));
    assert(game.gold == 47);
    assert(game_get_item(&game, "Меч") == 0);

    game_free(&game);
    quest_list_free(&quests);
}

static void test_remove_unequips(void) {
    game_state game;
    game_init(&game);

    game.level = 1;
    assert(game_add_item(&game, "Меч", 1, ITEM_WEAPON, 5, 1, 10, 4, 0, 0));
    assert(game_equip_weapon(&game, "Меч"));
    assert(game_remove_item(&game, "Меч", 1));
    assert(game.equipped_weapon == NULL);
    assert(game_effective_attack(&game) == 1);

    game_free(&game);
}

int main(void) {
    test_potion();
    test_equip_and_stats();
    test_broken_and_zero_durability();
    test_wear_chance();
    test_save_equipment();
    test_remove_unequips();
    test_gold_buy_sell();
    return 0;
}
