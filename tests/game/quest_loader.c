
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
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "SECTION_BEGIN ITEMS\n"
        "name \"Золотая монета\"\n"
        "price 1\n"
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

    game_state game;
    game_init(&game);

    assert(quest_reward_apply(&rats->reward, &game));
    assert(game.level == 2);
    assert(game.experience == 50);
    assert(game_get_item(&game, "Золотая монета") == 5);

    game_free(&game);
    quest_list_free(&quests);
    parser_free(file);

    return 0;
}
