#include <assert.h>
#include <string.h>

#include "game.h"
#include "parser.h"
#include "quest_loader.h"
#include "quest_state.h"
#include "quest_reward.h"

int main(void) {
    const char *source =
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "\"Крысы\"\n"
        "target 20\n"
        "repeatable 1\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "experience 150\n"
        "item \"Золотая монета\" 5\n"
        "item \"Зелье лечения\" 2\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "SECTION_BEGIN ITEMS\n"
        "name \"Золотая монета\"\n"
        "price 1\n"
        "name \"Железный меч\"\n"
        "type weapon\n"
        "price 50\n"
        "attack 12\n"
        "durability 100\n"
        "level 3\n"
        "name \"Кожаный доспех\"\n"
        "type armor\n"
        "price 40\n"
        "defense 5\n"
        "durability 80\n"
        "level 2\n"
        "name \"Зелье лечения\"\n"
        "type potion\n"
        "price 15\n"
        "heal 30\n"
        "SECTION_END ITEMS\n"
        "FILE_END\n";

    int errors = 0;
    ast_file *file = parser_parse(source, &errors);

    assert(file != NULL);
    assert(errors == 0);

    quest_list quests;
    quest_list_init(&quests);

    assert(quest_load_from_ast(&quests, file) == 1);

    quest_progress *rats = quest_find(&quests, "Крысы");

    assert(rats != NULL);
    assert(rats->target == 20);
    assert(rats->repeatable == 1);
    assert(rats->reward.experience == 150);
    assert(rats->reward.items != NULL);
    assert(strcmp(rats->reward.items->name, "Золотая монета") == 0);
    assert(rats->reward.items->count == 5);

    const quest_item *coin = quest_find_item(&quests, "Золотая монета");
    assert(coin != NULL);
    assert(coin->kind == ITEM_MISC);
    assert(coin->price == 1);

    const quest_item *sword = quest_find_item(&quests, "Железный меч");
    assert(sword != NULL);
    assert(sword->kind == ITEM_WEAPON);
    assert(sword->price == 50);
    assert(sword->attack == 12);
    assert(sword->durability == 100);
    assert(sword->required_level == 3);

    const quest_item *armor = quest_find_item(&quests, "Кожаный доспех");
    assert(armor != NULL);
    assert(armor->kind == ITEM_ARMOR);
    assert(armor->defense == 5);
    assert(armor->durability == 80);
    assert(armor->required_level == 2);

    const quest_item *potion = quest_find_item(&quests, "Зелье лечения");
    assert(potion != NULL);
    assert(potion->kind == ITEM_POTION);
    assert(potion->heal == 30);
    assert(potion->price == 15);

    game_state game;
    game_init(&game);

    assert(quest_reward_apply(&rats->reward, &game, &quests));
    assert(game.level == 2);
    assert(game.experience == 70);
    assert(game_get_item(&game, "Золотая монета") == 5);
    assert(game_get_item(&game, "Зелье лечения") == 2);

    const game_item *inv_potion = game_find_item(&game, "Зелье лечения");
    assert(inv_potion != NULL);
    assert(inv_potion->kind == ITEM_POTION);
    assert(inv_potion->heal == 30);

    game.health = 10;
    assert(game_use_potion(&game, "Зелье лечения"));
    assert(game.health == 40);
    assert(game_get_item(&game, "Зелье лечения") == 1);

    game_free(&game);
    quest_list_free(&quests);
    ast_file_free(file);

    return 0;
}
