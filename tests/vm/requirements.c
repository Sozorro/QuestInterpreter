
#include "game.h"
#include "parser.h"
#include "script.h"
#include "vm.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    const char *source =
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "\"Проверка условий\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "level >= 2\n"
        "health > 30\n"
        "attack == 5\n"
        "defense != 0\n"
        "item \"Старый ключ\" >= 2\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Первый доступ открыт.\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "\"Проверка остальных сравнений\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "level <= 2\n"
        "health < 60\n"
        "attack >= 5\n"
        "defense <= 2\n"
        "item \"Старый ключ\" == 2\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Второй доступ открыт.\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "\"Недоступный квест\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "level < 2\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Этого сообщения быть не должно.\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "\"Квест без условий\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Квест без условий запущен.\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "FILE_END\n";

    int errors = 0;

    ast_file *ast = parser_parse(source, &errors);
    assert(ast != NULL);
    assert(errors == 0);

    script_file *script = script_parse(ast, &errors);
    assert(script != NULL);
    assert(errors == 0);

    vm_state state;
    vm_init(&state);

    assert(state.game.level == 1);
    assert(state.game.health == 100);
    assert(state.game.max_health == 100);
    assert(state.game.attack == 1);
    assert(state.game.defense == 1);
    assert(state.game.experience == 0);

    state.game.level = 2;
    state.game.health = 50;
    state.game.attack = 5;
    state.game.defense = 2;

    assert(game_add_item(&state.game, "Ключ", 2, ITEM_MISC, 0, 0, 0, 0, 0, 0));

    FILE *output = tmpfile();
    assert(output != NULL);

    assert(vm_execute(script, &state, output, &errors));
    assert(errors == 0);

    assert(fseek(output, 0, SEEK_SET) == 0);

    char actual[512];
    size_t count = fread(actual, 1, sizeof(actual) - 1, output);
    actual[count] = '\0';

    const char *expected =
        "Первый доступ открыт.\n"
        "Второй доступ открыт.\n"
        "Условия квеста не выполнены.\n"
        "Квест без условий запущен.\n";

    assert(strcmp(actual, expected) == 0);

    fclose(output);
    vm_free(&state);
    script_free(script);
    ast_file_free(ast);

    printf("PASS: requirements\n");
    return 0;
}
