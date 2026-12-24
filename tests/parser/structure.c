
#include <stdio.h>
#include <string.h>
#include "parser.h"

int main(void)
{
    const char *source =
        "FILE_BEGIN\n"
        "QUEST_BEGIN\n"

        "SECTION_BEGIN INFO\n"
        "name = \"Убить 20 крыс\"\n"
        "SECTION_END INFO\n"

        "SECTION_BEGIN NEED\n"
        "level = 1\n"
        "SECTION_END NEED\n"

        "SECTION_BEGIN DO\n"
        "say \"Иди и убей крыс\"\n"
        "SECTION_END DO\n"

        "SECTION_BEGIN GIVE\n"
        "exp = 10\n"
        "SECTION_END GIVE\n"

        "SECTION_BEGIN END\n"
        "say \"Задание завершено\"\n"
        "SECTION_END END\n"

        "QUEST_END\n"
        "FILE_END\n";

    int errors = 0;
    ast_file *file = parser_parse(source, &errors);

    if (file == NULL || errors != 0) {
        printf("FAIL: parser обнаружил ошибки\n");
        ast_file_free(file);
        return 1;
    }

    if (file->quests == NULL || file->quests->next != NULL) {
        printf("FAIL: неверное количество квестов\n");
        ast_file_free(file);
        return 1;
    }

    ast_section *section = file->quests->sections;
    int count = 0;

    while (section != NULL) {
        count++;
        section = section->next;
    }

    if (count != 5) {
        printf("FAIL: ожидалось пять секций\n");
        ast_file_free(file);
        return 1;
    }

    ast_file_free(file);

    printf("Структура файла разобрана правильно\n");
    return 0;
}
