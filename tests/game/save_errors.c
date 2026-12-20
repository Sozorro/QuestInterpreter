#include <assert.h>
#include <stdio.h>

#include "game.h"
#include "quest_state.h"
#include "save.h"

static void write_save(const char *text) {
    FILE *file = fopen("tests/game/.bad_save", "w");

    assert(file != NULL);
    assert(fputs(text, file) >= 0);
    assert(fclose(file) == 0);
}

int main(void) {
    game_state game;
    quest_list quests;

    game_init(&game);
    quest_list_init(&quests);

    game.level = 2;
    game.experience = 50;

    assert(quest_add(&quests, "Текущий квест", 5));
    assert(quest_start(&quests, "Текущий квест"));
    assert(quest_advance(&quests, "Текущий квест", 2));

    write_save(
        "QUEST_SAVE_1\n"
        "PLAYER 2 50 100 100 1 1\n"
        "QUEST GG 2 5 1\n"
        "END\n"
    );

    assert(!game_load("tests/game/.bad_save", &game, &quests));
    assert(game.level == 2);
    assert(game.experience == 50);

    quest_progress *current = quest_find(&quests, "Текущий квест");

    assert(current != NULL);
    assert(current->progress == 2);
    assert(current->status == QUEST_ACTIVE);

    write_save(
        "QUEST_SAVE_1\n"
        "PLAYER 2 50 100 100 1 1\n"
        "QUEST D0A2D0B5D0BAD183D189D0B8D0B920D0BAD0B2D0B5D181D182 2 5 1\n"
        "QUEST D094D180D183D0B3D0BED0B920D0BAD0B2D0B5D181D182 0 1 1\n"
        "END\n"
    );

    assert(!game_load("tests/game/.bad_save", &game, &quests));

    write_save(
        "QUEST_SAVE_1\n"
        "PLAYER 2 50 100 100 1 1\n"
        "END\n"
        "EXTRA\n"
    );

    assert(!game_load("tests/game/.bad_save", &game, &quests));

    game_free(&game);
    quest_list_free(&quests);
    remove("tests/game/.bad_save");

    return 0;
}