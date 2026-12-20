
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "quest_state.h"
#include "save.h"

#define CHECK(value) do { \
    if (!(value)) { \
        fprintf(stderr, "FAIL: строка %d\n", __LINE__); \
        return 1; \
    } \
} while (0)

int main(void) {
    game_state game;
    game_state loaded_game;
    quest_list quests;
    quest_list loaded_quests;

    game_init(&game);
    game_init(&loaded_game);
    quest_list_init(&quests);
    quest_list_init(&loaded_quests);

    CHECK(quest_add(&quests, "Бесконечные крысы", 2));

    quest_progress *quest = quest_find(&quests, "Бесконечные крысы");
    CHECK(quest != NULL);
    CHECK(quest_set_repeatable(quest, 1));

    CHECK(quest_add_requirement(quest, QUEST_NEED_LEVEL,
                                QUEST_COMPARE_GREATER_EQUAL,
                                NULL, 1, 1));

    CHECK(quest_start_checked(&quests, quest->name, &game));
    CHECK(quest_advance(&quests, quest->name, 2));
    CHECK(quest_complete(&quests, quest->name));

    CHECK(quest->status == QUEST_AVAILABLE);
    CHECK(quest->progress == 0);
    CHECK(quest->repeatable == 1);

    CHECK(quest_start_checked(&quests, quest->name, &game));
    CHECK(quest_advance(&quests, quest->name, 1));

    CHECK(game_save("tests/game/repeatable.save", &game, &quests));
    CHECK(game_load("tests/game/repeatable.save", &loaded_game, &loaded_quests));

    quest_progress *loaded = quest_find(&loaded_quests, "Бесконечные крысы");

    CHECK(loaded != NULL);
    CHECK(loaded->repeatable == 1);
    CHECK(loaded->status == QUEST_ACTIVE);
    CHECK(loaded->progress == 1);
    CHECK(loaded->target == 2);
    CHECK(loaded->requirements != NULL);
    CHECK(loaded->requirements->kind == QUEST_NEED_LEVEL);
    CHECK(loaded->requirements->number == 1);

    CHECK(quest_advance(&loaded_quests, loaded->name, 1));
    CHECK(quest_complete(&loaded_quests, loaded->name));
    CHECK(loaded->status == QUEST_AVAILABLE);
    CHECK(loaded->progress == 0);

    CHECK(quest_start_checked(&loaded_quests, loaded->name, &loaded_game));

    remove("tests/game/repeatable.save");
    game_free(&game);
    game_free(&loaded_game);
    quest_list_free(&quests);
    quest_list_free(&loaded_quests);

    puts("PASS: repeatable");
    return 0;
}
