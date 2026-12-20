#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "quest_menu.h"

int main(void) {
    quest_list list;
    char buffer[1024];
    FILE *output;

    quest_list_init(&list);

    assert(quest_add(&list, "Крысы", 20));
    assert(quest_add(&list, "Старый ключ", 1));
    assert(quest_start(&list, "Крысы"));
    assert(quest_advance(&list, "Крысы", 5));
    assert(quest_cancel(&list, "Крысы"));

    output = tmpfile();
    assert(output != NULL);

    quest_menu_print(output, &list);

    rewind(output);
    size_t size = fread(buffer, 1, sizeof(buffer) - 1, output);
    buffer[size] = '\0';

    assert(strstr(buffer, "Крысы") != NULL);
    assert(strstr(buffer, "Отменён") != NULL);
    assert(strstr(buffer, "5/20") != NULL);
    assert(strstr(buffer, "Старый ключ") != NULL);

    fclose(output);

    output = tmpfile();
    assert(output != NULL);

    quest_menu_print_status(output, &list, QUEST_CANCELLED);

    rewind(output);
    size = fread(buffer, 1, sizeof(buffer) - 1, output);
    buffer[size] = '\0';

    assert(strstr(buffer, "Крысы") != NULL);
    assert(strstr(buffer, "5/20") != NULL);

    fclose(output);
    quest_list_free(&list);

    return 0;
}