
#include <stdio.h>

#include "parser.h"

/* Проверяем, что неправильный файл вызывает ошибку. */
static int expect_error(const char *name, const char *source)
{
    int errors = 0;
    ast_file *file = parser_parse(source, &errors);

    ast_file_free(file);

    if (errors == 0) {
        printf("FAIL: %s — ошибка не обнаружена\n", name);
        return 1;
    }

    printf("PASS: %s\n", name);
    return 0;
}

int main(void)
{
    int failed = 0;

    /* Нет FILE_BEGIN. */
    failed += expect_error(
        "missing_file_begin",
        "FILE_END\n"
    );

    /* Нет FILE_END. */
    failed += expect_error(
        "missing_file_end",
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Тест\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "level = 1\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Тест\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "exp = 10\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "say \"Готово\"\n"
        "SECTION_END END\n"
        "QUEST_END\n"
    );

    /* Нет QUEST_END. */
    failed += expect_error(
        "missing_quest_end",
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Тест\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "level = 1\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Тест\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "exp = 10\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "say \"Готово\"\n"
        "SECTION_END END\n"
        "FILE_END\n"
    );

    /* В квесте отсутствует секция GIVE. */
    failed += expect_error(
        "missing_section",
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Тест\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "level = 1\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Тест\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN END\n"
        "say \"Готово\"\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "FILE_END\n"
    );

    /* Секция INFO объявлена дважды. */
    failed += expect_error(
        "duplicate_section",
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Тест\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Другой тест\"\n"
        "SECTION_END INFO\n"
        "SECTION_BEGIN NEED\n"
        "level = 1\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Тест\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "exp = 10\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "say \"Готово\"\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "FILE_END\n"
    );

    /* Неизвестное имя секции. */
    failed += expect_error(
        "unknown_section",
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN UNKNOWN\n"
        "SECTION_END UNKNOWN\n"
        "QUEST_END\n"
        "FILE_END\n"
    );

    /* Содержимое квеста находится вне QUEST_BEGIN. */
    failed += expect_error(
        "quest_outside_file",
        "FILE_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Тест\"\n"
        "SECTION_END INFO\n"
        "FILE_END\n"
    );

        /* Имя закрывающей секции не совпадает. */
    failed += expect_error(
        "mismatched_section_end",
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Тест\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN NEED\n"
        "level = 1\n"
        "SECTION_END NEED\n"
        "SECTION_BEGIN DO\n"
        "say \"Тест\"\n"
        "SECTION_END DO\n"
        "SECTION_BEGIN GIVE\n"
        "exp = 10\n"
        "SECTION_END GIVE\n"
        "SECTION_BEGIN END\n"
        "say \"Готово\"\n"
        "SECTION_END END\n"
        "QUEST_END\n"
        "FILE_END\n"
    );

    /* После SECTION_END отсутствует имя. */
    failed += expect_error(
        "missing_section_end_name",
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"
        "SECTION_BEGIN INFO\n"
        "name = \"Тест\"\n"
        "SECTION_END\n"
        "QUEST_END\n"
        "FILE_END\n"
    );

    if (failed != 0) {
        printf("Ошибок в тестах парсера: %d\n", failed);
        return 1;
    }

    printf("Все негативные тесты парсера пройдены\n");
    return 0;
}
