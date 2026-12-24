#include <stdio.h>

#include "main_menu.h"
#include "quests_menu.h"
#include "actions_menu.h"
#include "inventory_menu.h"
#include "game_actions.h"
#include "save.h"
#include "ui_input.h"

#define CLEAR_SCREEN "\033[2J\033[H"
#define SAVE_FILE "save.dat"

void ui_print_help(void) {
    printf(CLEAR_SCREEN);
    printf("\n=== ПОМОЩЬ ===\n");
    printf("menu  - открыть главное меню\n");
    printf("help  - показать эту справку\n");
    printf("exit / e  - выйти из игры\n");
    printf("\nДля просмотра игровых возможностей используйте MENU.\n");
}

void main_menu(game_state *game, quest_list *quests, game_actions *actions) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);
        printf("\n=== ГЛАВНОЕ МЕНЮ ===\n");
        printf("1. Квесты\n");
        printf("2. Действия\n");
        printf("3. Персонаж\n");
        printf("4. Инвентарь\n");
        printf("5. Магазин\n");
        printf("6. Сохранить игру\n");
        printf("7. Загрузить игру\n");
        printf("0. Назад\n");

        int result = ui_read_choice("Выбор: ", 0, 7, &choice);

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

        switch (choice) {
            case 1:
                quests_menu(quests, game);
                break;

            case 2:
                actions_menu(actions, quests);
                break;

            case 3:
                game_actions_print(stdout, actions);
                if (!ui_wait_enter()) {
                    return;
                }
                break;

            case 4:
                inventory_menu(game, quests);
                break;

            case 5:
                shop_menu(game, quests);
                break;

            case 6:
                if (game_save(SAVE_FILE, game, quests)) {
                    printf("Игра сохранена в %s.\n", SAVE_FILE);
                } else {
                    printf("Не удалось сохранить игру.\n");
                }
                if (!ui_wait_enter()) {
                    return;
                }
                break;

            case 7:
                if (game_load(SAVE_FILE, game, quests)) {
                    printf("Игра загружена из %s.\n", SAVE_FILE);
                } else {
                    printf("Не удалось загрузить сохранение.\n");
                }
                if (!ui_wait_enter()) {
                    return;
                }
                break;
        }
        
        //if (!ui_wait_enter()) {
        //    return;
        //}
    }
}
