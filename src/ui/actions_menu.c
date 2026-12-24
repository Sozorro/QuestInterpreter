#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "actions_menu.h"
#include "game_actions.h"
#include "ui_input.h"

#define MAX_SEARCH_TARGETS 64

#define CLEAR_SCREEN "\033[2J\033[H"

static int has_active_action(const quest_list *quests, quest_action_flags action) {
    if (quests == NULL) {
        return 0;
    }

    for (const quest_progress *quest = quests->quests;
         quest != NULL; quest = quest->next) {
        if (quest->status != QUEST_ACTIVE) {
            continue;
        }

        for (const quest_action_requirement *req = quest->action_requirements;
             req != NULL; req = req->next) {
            if (req->action == action && req->progress < req->count) {
                return 1;
            }
        }
    }

    return 0;
}

static int collect_search_targets(
    const quest_list *quests,
    const char *targets[],
    int max_targets
) {
    if (quests == NULL || targets == NULL || max_targets <= 0) {
        return 0;
    }

    int count = 0;

    for (const quest_progress *quest = quests->quests;
         quest != NULL; quest = quest->next) {

        if (quest->status != QUEST_ACTIVE) {
            continue;
        }

        for (const quest_action_requirement *req = quest->action_requirements;
             req != NULL; req = req->next) {

            if (req->action != QUEST_ACTION_SEARCH ||
                req->progress >= req->count ||
                req->target == NULL || req->target[0] == '\0') {
                continue;
            }

            int duplicate = 0;

            for (int i = 0; i < count; i++) {
                if (strcmp(targets[i], req->target) == 0) {
                    duplicate = 1;
                    break;
                }
            }

            if (!duplicate && count < max_targets) {
                targets[count++] = req->target;
            }
        }
    }

    return count;
}

static int get_active_guess_answer(const quest_list *quests, int *answer) {
    if (quests == NULL || answer == NULL) {
        return 0;
    }

    for (const quest_progress *quest = quests->quests; quest != NULL; quest = quest->next) {
        if (quest->status != QUEST_ACTIVE) {
            continue;
        }

        for (const quest_action_requirement *req = quest->action_requirements; req != NULL; req = req->next) {
            if (req->action != QUEST_ACTION_GUESS ||
                req->progress >= req->count ||
                req->target == NULL) {
                continue;
            }

            char *end = NULL;
            long value = strtol(req->target, &end, 10);

            if (end == req->target || *end != '\0' || value < 1 || value > 10) {
                continue;
            }

            *answer = (int)value;
            return 1;
        }
    }

    return 0;
}


void actions_menu(game_actions *actions, quest_list *quests) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);

        const char *search_targets[MAX_SEARCH_TARGETS];

        int search_count = collect_search_targets(
            quests,
            search_targets,
            MAX_SEARCH_TARGETS
        );

        int guess_available = has_active_action(quests, QUEST_ACTION_GUESS);
        int guess_choice = search_count + 2;
        int max_choice = guess_available ? guess_choice : search_count + 1;

        printf("\n=== ДЕЙСТВИЯ ===\n");
        printf("1. Сражаться с монстром\n");

        for (int i = 0; i < search_count; i++) {
            printf("%d. Искать предмет: %s\n",
                i + 2, search_targets[i]);
        }

        if (guess_available) {
            printf("%d. Угадать число\n", guess_choice);
        }

        printf("0. Назад\n");

        int result = ui_read_choice("Выбор: ", 0, max_choice, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!ui_wait_enter()) {
                return;
            }
            continue;
        }

        if (choice == 0) {
            return;
        }

        if (choice >= 2 && choice < 2 + search_count) {
            const char *item_name = search_targets[choice - 2];

            if (game_search(actions, item_name, 1)) {
                printf("Попытка поиска завершена.\n");
            } else {
                printf("Поиск прерван или не выполнен.\n");
            }

            if (!ui_wait_enter()) {
                return;
            }

            continue;
        }

        if (guess_available && choice == guess_choice) {
            int answer;

            if (!get_active_guess_answer(quests, &answer)) {
                printf("Нет доступного требования с корректным числом от 1 до 10.\n");
            } else if (game_guess(actions, answer)) {
                printf("Попытка завершена.\n");
            } else {
                printf("Попытка прервана или недоступна.\n");
            }

            if (!ui_wait_enter()) {
                return;
            }

            continue;
        }

        switch (choice) {
            case 1: {
                if (quests->monsters == NULL) {
                    printf("В каталоге нет монстров.\n");
                    break;
                }

                if (actions->game->health <= 0) {
                    printf("Вы мертвы и не можете сражаться. Восстановите здоровье.\n");
                    break;
                }

                int count = 0;

                printf("\n=== ДОСТУПНЫЕ МОНСТРЫ ===\n");

                for (const quest_monster *monster = quests->monsters;
                     monster != NULL; monster = monster->next) {
                    printf("%d. %s (HP: %d, атака: %d, защита: %d)\n",
                           ++count, monster->name,
                           monster->health, monster->attack,
                           monster->defense);
                }

                printf("0. Назад\n");

                int selected = 0;
                int pick_result = ui_read_choice(
                    "Выберите монстра: ", 0, count, &selected);

                if (pick_result == 0) {
                    break;
                }

                if (pick_result < 0) {
                    if (!ui_wait_enter()) {
                        return;
                    }
                    break;
                }

                if (selected == 0) {
                    break;
                }

                const quest_monster *selected_monster = quests->monsters;

                for (int i = 1; i < selected && selected_monster != NULL; i++) {
                    selected_monster = selected_monster->next;
                }

                if (selected_monster == NULL) {
                    printf("Монстр не найден.\n");
                    break;
                }

                if (game_fight(actions, selected_monster->name)) {
                    printf("Сражение завершено.\n");
                }

                break;
            }
        }

        if (!ui_wait_enter()) {
            return;
        }
    }
}
