#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "parser.h"
#include "script.h"
#include "vm.h"

static const char *source =
    "FILE_BEGIN\n"
    "QUEST_BEGIN\n"
    "SECTION_BEGIN INFO\n"
    "Test quest\n"
    "SECTION_END INFO\n"
    "SECTION_BEGIN NEED\n"
    "SECTION_END NEED\n"
    "SECTION_BEGIN DO\n"
    "say \"Hello, adventurer!\"\n"
    "set $gold = 10\n"
    "set $rats = 20\n"
    "set $gold = 25\n"
    "SECTION_END DO\n"
    "SECTION_BEGIN GIVE\n"
    "SECTION_END GIVE\n"
    "SECTION_BEGIN END\n"
    "SECTION_END END\n"
    "QUEST_END\n"
    "FILE_END\n";

int main(void)
{
    int errors = 0;

    /* Сначала разбираем файл и команды. */
    ast_file *ast = parser_parse(source, &errors);

    assert(ast != NULL);
    assert(errors == 0);

    script_file *script = script_parse(ast, &errors);

    assert(script != NULL);
    assert(errors == 0);

    /* Создаём состояние игры. */
    vm_state state;
    vm_init(&state);

    /* Перенаправляем вывод в файл, чтобы проверить его. */
    FILE *output = tmpfile();

    assert(output != NULL);

    assert(vm_execute(script, &state, output, &errors) == 1);
    assert(errors == 0);

    /* Проверяем вывод команды say. */
    assert(fflush(output) == 0);
    assert(fseek(output, 0, SEEK_SET) == 0);

    char buffer[128];
    size_t size = fread(buffer, 1, sizeof(buffer) - 1, output);
    buffer[size] = '\0';

    assert(strcmp(buffer, "Hello, adventurer!\n") == 0);

    /* Проверяем значения переменных. */
    int value = 0;

    assert(vm_get(&state, "$gold", &value) == 1);
    assert(value == 25);

    assert(vm_get(&state, "$rats", &value) == 1);
    assert(value == 20);

    assert(vm_get(&state, "$unknown", &value) == 0);

    fclose(output);
    vm_free(&state);
    script_free(script);
    ast_file_free(ast);

    puts("PASS: vm_execute");

    return 0;
}