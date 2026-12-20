#include "quest_menu.h"

static const char *status_name(quest_status status) {
    switch (status) {
        case QUEST_AVAILABLE:
            return "Доступен";
        case QUEST_ACTIVE:
            return "Выполняется";
        case QUEST_INTERRUPTED:
            return "Прерван";
        case QUEST_CANCELLED:
            return "Отменён";
        case QUEST_COMPLETED:
            return "Завершён";
    }

    return "Неизвестен";
}

void quest_menu_print(FILE *output, const quest_list *list) {
    const quest_progress *current;

    if (output == NULL || list == NULL) {
        return;
    }

    fprintf(output, "=== Список квестов ===\n");

    current = list->quests;

    if (current == NULL) {
        fprintf(output, "Квестов пока нет.\n");
        return;
    }

    while (current != NULL) {
        fprintf(output, "%s | %s | %d/%d\n",
                current->name,
                status_name(current->status),
                current->progress,
                current->target);

        current = current->next;
    }
}

void quest_menu_print_status(FILE *output, const quest_list *list, quest_status status) {
    const quest_progress *current;
    int found = 0;

    if (output == NULL || list == NULL) {
        return;
    }

    current = list->quests;

    while (current != NULL) {
        if (current->status == status) {
            fprintf(output, "%s | %d/%d\n",
                    current->name,
                    current->progress,
                    current->target);
            found = 1;
        }

        current = current->next;
    }

    if (!found) {
        fprintf(output, "Квестов в этой категории нет.\n");
    }
}

void quest_menu_print_active(FILE *output, const quest_list *list) {
    quest_menu_print_status(output, list, QUEST_ACTIVE);
}