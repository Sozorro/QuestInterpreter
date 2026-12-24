#include <stdio.h>

#include "quests_menu.h"
#include "quest_menu.h"
#include "ui_input.h"

#define CLEAR_SCREEN "\033[2J\033[H"

static int match_status(const quest_progress *quest, const void *ctx) {
    if (quest == NULL || ctx == NULL) {
        return 0;
    }

    return quest->status == *(const quest_status *)ctx;
}

static int match_available(const quest_progress *quest, const void *ctx) {
    const game_state *game = ctx;

    return quest != NULL && game != NULL &&
           quest->status == QUEST_AVAILABLE &&
           quest_check_requirements(quest, game);
}

static int match_any(const quest_progress *quest, const void *ctx) { 
    (void)ctx; 
    return quest != NULL; 
}

static int match_condition_failed(const quest_progress *quest, const void *ctx) {
    const game_state *game = ctx;

    if (quest == NULL || game == NULL) {
        return 0;
    }

    return quest->status == QUEST_AVAILABLE && !quest_check_requirements(quest, game);
}

void quests_menu(quest_list *quests, game_state *game) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);        
        printf("\n=== КВЕСТЫ ===\n");
        printf("1. Все квесты\n");
        printf("2. Доступные квесты\n");
        printf("3. Активные квесты\n");
        printf("4. Не выполнено условие\n");
        printf("5. Отменённые квесты\n");
        printf("6. Выполненные квесты\n");
        printf("0. Назад\n");

        int result = ui_read_choice("Выбор: ", 0, 6, &choice);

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

        quest_match_fn match = NULL;
        const void *ctx = NULL;
        quest_status status = QUEST_AVAILABLE;

        switch (choice) {
            case 1:
                match = match_any;
                break;

            case 2:
                match = match_available;
                ctx = game;
                break;

            case 3:
                match = match_status;
                status = QUEST_ACTIVE;
                ctx = &status;
                break;

            case 4:
                match = match_condition_failed;
                ctx = game;
                break;

            case 5:
                match = match_status;
                status = QUEST_CANCELLED;
                ctx = &status;
                break;

            case 6:
                match = match_status;
                status = QUEST_COMPLETED;
                ctx = &status;
                break;
        }

category_view:;
        int count = quest_menu_count_matching(quests, match, ctx);

        if (count == 0) {
            printf("\nКвестов в этой категории нет.\n");

            if (!ui_wait_enter()) {
                return;
            }
            continue;
        }

        quest_menu_print_indexed(stdout, quests, match, ctx);

        int pick;
        int pick_result = ui_read_choice("Квест (0 — назад к категориям): ", 0, count, &pick);

        if (pick_result == 0) {
            continue;
        }

        if (pick_result < 0) {
            if (!ui_wait_enter()) {
                return;
            }
            goto category_view;
        }

        if (pick == 0) {
            continue;
        }

        quest_progress *quest = quest_menu_quest_at_matching(quests, match, ctx, pick);

        if (quest == NULL) {
            continue;
        }

        quest_menu_print_details(stdout, quest, game);

        if (choice == 4 || choice == 6) {
            //printf("0. Назад к категориям\n");
            if (!ui_wait_enter()) {
                return;
            }
            continue;
        }

        printf("0. Назад к категориям\n");

        int action_count = 0;

        switch (choice) {
            case 1:   // Все квесты: действия зависят от статуса этого квеста.
                if (quest->status == QUEST_AVAILABLE) {
                    printf("1. Принять\n");
                    action_count = 1;
                } else if (quest->status == QUEST_ACTIVE) {
                    printf("1. Отменить\n");
                    printf("2. Добавить прогресс вручную\n");
                    action_count = 2;
                } else if (quest->status == QUEST_CANCELLED) {
                    printf("1. Возобновить\n");
                    action_count = 1;
                }
                break;

            case 2:   // Доступные квесты.
                printf("1. Принять\n");
                action_count = 1;
                break;

            case 3:   // Активные квесты.
                printf("1. Отменить\n");
                printf("2. Добавить прогресс вручную\n");
                action_count = 2;
                break;

            case 5:   // Отменённые квесты.
                printf("1. Возобновить\n");
                action_count = 1;
                break;
        }

        int action;
        int action_result = ui_read_choice("Выбор: ", 0, action_count, &action);

        if (action_result == 0) {
            continue;
        }

        if (action_result < 0) {
            if (!ui_wait_enter()) {
                return;
            }
            goto category_view;
        }

        if (action == 0) {
            continue;
        }

        switch (choice) {
            case 1:
                if (quest->status == QUEST_AVAILABLE && action == 1) {
                    if (quest_start_checked(quests, quest->name, game)) {
                        printf("\nКвест начат.\n");
                    } else {
                        printf("Не удалось начать квест. Проверьте доступность и требования.\n");
                    }
                } else if (quest->status == QUEST_ACTIVE && action == 1) {
                    if (quest_cancel(quests, quest->name)) {
                        printf("Квест отменён.\n");
                    } else {
                        printf("Не удалось отменить квест.\n");
                    }
                } else if (quest->status == QUEST_ACTIVE && action == 2) {
                    int amount;
                    if (ui_read_number("Количество прогресса: ", &amount) &&
                        quest_advance(quests, quest->name, amount)) {
                        printf("Прогресс обновлён.\n");
                    } else {
                        printf("Не удалось изменить прогресс.\n");
                    }
                } else if (quest->status == QUEST_CANCELLED && action == 1) {
                    if (quest_resume_checked(quests, quest->name, game)) {
                        printf("Квест возобновлён.\n");
                    } else {
                        printf("Не удалось возобновить квест.\n");
                    }
                }
                break;

            case 2:
                if (action == 1 && quest_start_checked(quests, quest->name, game)) {
                    printf("\nКвест начат.\n");
                } else {
                    printf("\nНе удалось начать квест. Проверьте доступность и требования.\n");
                }
                break;

            case 3:
                if (action == 1) {
                    if (quest_cancel(quests, quest->name)) {
                        printf("Квест отменён.\n");
                    } else {
                        printf("Не удалось отменить квест.\n");
                    }
                } else if (action == 2) {
                int amount;
                    if (ui_read_number("Количество прогресса: ", &amount) &&
                        quest_advance(quests, quest->name, amount)) {
                        printf("Прогресс обновлён.\n");
                    } else {
                        printf("Не удалось изменить прогресс.\n");
                    }
                }
                break;

            case 5:
                if (action == 1 && quest_resume_checked(quests, quest->name, game)) {
                    printf("Квест возобновлён.\n");
                } else {
                    printf("Не удалось возобновить квест.\n");
                }
                break;
        }

        if (!ui_wait_enter()) { 
            return; 
        }
        printf(CLEAR_SCREEN);
        goto category_view;
    }
}
