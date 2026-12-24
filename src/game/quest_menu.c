#include "game.h"
#include "quest_menu.h"

static const char *status_name(quest_status status) {
    switch (status) {
        case QUEST_AVAILABLE:
            return "Доступен";
        case QUEST_ACTIVE:
            return "Выполняется";
        case QUEST_CANCELLED:
            return "Отменён";
        case QUEST_COMPLETED:
            return "Завершён";
    }

    return "Неизвестен";
}

static const char *compare_name(quest_compare_kind compare) {
    switch (compare) {
        case QUEST_COMPARE_GREATER_EQUAL:
            return "не меньше";
        case QUEST_COMPARE_GREATER:
            return "больше";
        case QUEST_COMPARE_EQUAL:
            return "ровно";
        case QUEST_COMPARE_NOT_EQUAL:
            return "не";
        case QUEST_COMPARE_LESS_EQUAL:
            return "не больше";
        case QUEST_COMPARE_LESS:
            return "меньше";
    }

    return "???";
}


static void print_requirement_kind(FILE *output, const quest_requirement *requirement) {
    switch (requirement->kind) {
        case QUEST_NEED_LEVEL:
            fprintf(output, "уровень");
            break;
        case QUEST_NEED_HEALTH:
            fprintf(output, "здоровье");
            break;
        case QUEST_NEED_ATTACK:
            fprintf(output, "атака");
            break;
        case QUEST_NEED_DEFENSE:
            fprintf(output, "защита");
            break;
        case QUEST_NEED_ITEM:
            fprintf(output, "предмет \"%s\"", requirement->item != NULL ? requirement->item : "?");
            break;
    }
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

void quest_menu_print_details(FILE *output, const quest_progress *quest, const game_state *game) {
    if (output == NULL || quest == NULL || quest->name == NULL) {
        return;
    }

    fprintf(output, "\n=== %s ===\n", quest->name);
    fprintf(output, "Описание: %s\n", quest->description != NULL ? quest->description : "(нет)");
    fprintf(output, "Статус: %s\n", status_name(quest->status));
    fprintf(output, "Прогресс: %d/%d\n", quest->progress, quest->target);
    fprintf(output, "Повторяемый: %s\n", quest->repeatable ? "да" : "нет");

    if (quest->action_requirements == NULL) {
        fprintf(output, "Действия: нет\n");
    } else {
        fprintf(output, "Действия:\n");

        for (const quest_action_requirement *req = quest->action_requirements; req != NULL; req = req->next) {
            const char *action_name = "неизвестно";

            switch (req->action) {
                case QUEST_ACTION_FIGHT:
                    action_name = "сражение";
                    break;
                case QUEST_ACTION_SEARCH:
                    action_name = "поиск";
                    break;
                case QUEST_ACTION_GUESS:
                    action_name = "угадывание";
                    break;
                default:
                    break;
            }

            if (req->action == QUEST_ACTION_GUESS) {
                fprintf(output, "  - %s (%d/%d)\n",
                        action_name, req->progress, req->count);
            } else {
                fprintf(output, "  - %s: %s (%d/%d)\n",
                        action_name, req->target != NULL ? req->target : "?",
                        req->progress, req->count);
            }
        }
    }

    if (quest->requirements == NULL) {
        fprintf(output, "Требования: нет\n");
    } else {
        fprintf(output, "Требования:\n");

        for (const quest_requirement *requirement = quest->requirements; requirement != NULL; requirement = requirement->next) {
            fprintf(output, "  - ");
            print_requirement_kind(output, requirement);
            fprintf(output, " %s %d\n", compare_name(requirement->compare), requirement->number);
        }
    }

    fprintf(output, "Условие выполнено: %s\n",
            quest_check_requirements(quest, game) ? "да" : "нет");

    if (quest->reward.experience == 0 && quest->reward.items == NULL) {
        fprintf(output, "Награда: нет\n");
    } else {
        fprintf(output, "Награда:\n");

        if (quest->reward.experience > 0) {
            fprintf(output, "  - Опыт: %d\n", quest->reward.experience);
        }

        for (const quest_reward_item *item = quest->reward.items;
             item != NULL; item = item->next) {
            fprintf(output, "  - %s x%d\n",
                    item->name != NULL ? item->name : "?",
                    item->count);
        }
    }
}

int quest_menu_count_matching(const quest_list *list, quest_match_fn match, const void *ctx) {
    int count = 0;

    if (list == NULL || match == NULL) {
        return 0;
    }

    for (const quest_progress *quest = list->quests; quest != NULL; quest = quest->next) {
        if (match(quest, ctx)) {
            count++;
        }
    }

    return count;
}

quest_progress *quest_menu_quest_at_matching(quest_list *list, quest_match_fn match, const void *ctx, int n) {
    int count = 0;

    if (list == NULL || match == NULL || n < 1) {
        return NULL;
    }

    for (quest_progress *quest = list->quests; quest != NULL; quest = quest->next) {
        if (match(quest, ctx)) {
            count++;
            if (count == n) {
                return quest;
            }
        }
    }

    return NULL;
}

void quest_menu_print_indexed(FILE *output, const quest_list *list, quest_match_fn match, const void *ctx) {
    int printed = 0;

    if (output == NULL || list == NULL || match == NULL) {
        return;
    }
    
    printf("\n");

    for (const quest_progress *quest = list->quests; quest != NULL; quest = quest->next) {
        if (match(quest, ctx)) {
            fprintf(output, "%d. %s | %s | %d/%d\n",
                    printed + 1, quest->name, status_name(quest->status),
                    quest->progress, quest->target);
            printed++;
        }
    }

    if (printed == 0) {
        fprintf(output, "Квестов в этой категории нет.\n");
    }
}