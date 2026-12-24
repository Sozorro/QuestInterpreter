#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "parser.h"
#include "script.h"

static const char *valid_source =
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
    "SECTION_END DO\n"
    "SECTION_BEGIN GIVE\n"
    "SECTION_END GIVE\n"
    "SECTION_BEGIN END\n"
    "SECTION_END END\n"
    "QUEST_END\n"
    "FILE_END\n";

static const char *invalid_source =
    "FILE_BEGIN\n"
    "QUEST_BEGIN\n"
    "SECTION_BEGIN INFO\n"
    "Test quest\n"
    "SECTION_END INFO\n"
    "SECTION_BEGIN NEED\n"
    "SECTION_END NEED\n"
    "SECTION_BEGIN DO\n"
    "dance\n"
    "SECTION_END DO\n"
    "SECTION_BEGIN GIVE\n"
    "SECTION_END GIVE\n"
    "SECTION_BEGIN END\n"
    "SECTION_END END\n"
    "QUEST_END\n"
    "FILE_END\n";

static void test_valid_commands(void)
{
    int parser_errors = 0;
    ast_file *ast = parser_parse(valid_source, &parser_errors);

    assert(ast != NULL);
    assert(parser_errors == 0);

    int script_errors = 0;
    script_file *script = script_parse(ast, &script_errors);

    assert(script != NULL);
    assert(script_errors == 0);

    script_command *say = script->quests->commands;

    assert(say != NULL);
    assert(say->kind == CMD_SAY);
    assert(strcmp(say->text, "Hello, adventurer!") == 0);

    script_command *set = say->next;

    assert(set != NULL);
    assert(set->kind == CMD_SET);
    assert(strcmp(set->variable, "$gold") == 0);
    assert(set->number == 10);
    assert(set->next == NULL);

    script_free(script);
    ast_file_free(ast);

    puts("PASS: valid_commands");
}

static void test_unknown_command(void)
{
    int parser_errors = 0;
    ast_file *ast = parser_parse(invalid_source, &parser_errors);

    assert(ast != NULL);
    assert(parser_errors == 0);

    int script_errors = 0;
    script_file *script = script_parse(ast, &script_errors);

    assert(script == NULL);
    assert(script_errors > 0);

    ast_file_free(ast);

    puts("PASS: unknown_command");
}

int main(void)
{
    test_valid_commands();
    test_unknown_command();

    return 0;
}