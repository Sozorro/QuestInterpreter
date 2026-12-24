#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "game_session.h"
#include "file_utils.h"
#include "parser.h"
#include "quest_state.h"
#include "game_actions.h"
#include "quest_loader.h"
#include "ui_input.h"
#include "main_menu.h"

#define NAME_SIZE 256
#define CLEAR_SCREEN "\033[2J\033[H"


static void print_help(void) {
    printf(CLEAR_SCREEN);
    printf("\n=== ПОМОЩЬ ===\n");
    printf("menu  - открыть главное меню\n");
    printf("help  - показать эту справку\n");
    printf("exit / e  - выйти из игры\n");
    printf("\nДля просмотра игровых возможностей используйте MENU.\n");
}

int game_session_run(const char *filename) {
    game_state game;
    quest_list quests;
    game_actions actions;
    ast_file *ast = NULL;
    char *text = NULL;

    game_init(&game);
    quest_list_init(&quests);

    if (filename != NULL) {
        FILE *file = fopen(filename, "r");

        if (file == NULL) {
            fprintf(stderr, "Не удалось открыть файл: %s\n", filename);
            quest_list_free(&quests);
            game_free(&game);
            return 1;
        }

        text = file_read_all(file);
        fclose(file);

        if (text == NULL) {
            fprintf(stderr, "Не удалось прочитать файл: %s\n", filename);
            quest_list_free(&quests);
            game_free(&game);
            return 1;
        }

        int errors = 0;
        ast = parser_parse(text, &errors);

        if (ast == NULL || errors > 0) {
            fprintf(stderr, "Ошибка разбора файла квестов.\n");
            ast_file_free(ast);
            free(text);
            quest_list_free(&quests);
            game_free(&game);
            return 1;
        }

        int loaded = quest_load_from_ast(&quests, ast);

        if (loaded < 0) {
            fprintf(stderr, "Не удалось загрузить квесты из файла.\n");
            ast_file_free(ast);
            free(text);
            quest_list_free(&quests);
            game_free(&game);
            return 1;
        }

        printf("Загружено квестов: %d\n", loaded);
        printf("Список квестов:\n");

        for (quest_progress *quest = quests.quests;
            quest != NULL;
            quest = quest->next) {
            printf("- %s\n", quest->name);
        }

        printf("\nЗагружено монстров:\n");

        if (quests.monsters == NULL) {
            printf("- Нет монстров\n");
        } else {
            for (quest_monster *monster = quests.monsters;
                monster != NULL;
                monster = monster->next) {
                printf("- %s (здоровье: %d, атака: %d, защита: %d)\n",
                    monster->name, monster->health,
                    monster->attack, monster->defense);
            }
        }

        printf("\nЗагружено предметов:\n");

        if (quests.items == NULL) {
            printf("- Нет предметов\n");
        } else {
            for (quest_item *item = quests.items;
                item != NULL;
                item = item->next) {
                printf("- [%s] %s (цена: %d)",
                       item_kind_name(item->kind), item->name, item->price);
                if (item->kind == ITEM_WEAPON) {
                    printf(" атака:%d прочн:%d ур:%d",
                           item->attack, item->durability, item->required_level);
                } else if (item->kind == ITEM_ARMOR) {
                    printf(" защита:%d прочн:%d ур:%d",
                           item->defense, item->durability, item->required_level);
                } else if (item->kind == ITEM_POTION) {
                    printf(" HP:%+d", item->heal);
                }
                printf("\n");
            }
        }

    } else {
        if (!quest_add_monster(&quests, "Крыса", 20, 4, 1, 5) ||
            !quest_add_item(&quests, "Ключ", ITEM_MISC, 1, 0, 0, 0, 0, 0) ||
            !quest_add(&quests, "Крысы", 20) ||
            !quest_add(&quests, "Ключ", 1) ||
            !quest_add(&quests, "Угадай число", 1)) {
            quest_list_free(&quests);
            game_free(&game);
            fprintf(stderr, "Не удалось создать начальные квесты.\n");
            return 1;
        }

        quest_progress *q;
        q = quest_find(&quests, "Крысы");
        if (q != NULL) {
            quest_add_action_requirement(q, QUEST_ACTION_FIGHT, "Крыса", 20);
            q->reward.experience = 150;
            quest_set_description(q, "Уничтожить крыс в подвале.");
        }

        q = quest_find(&quests, "Ключ");
        if (q != NULL) {
            quest_add_action_requirement(q, QUEST_ACTION_SEARCH, "Ключ", 1);
            q->reward.experience = 50;
            quest_set_description(q, "Найти старый ключ от чердака.");
        }

        q = quest_find(&quests, "Угадай число");
        if (q != NULL) {
            quest_add_action_requirement(q, QUEST_ACTION_GUESS, "5", 1);
            q->reward.experience = 50;
            quest_set_description(q, "Угадать число от 1 до 10.");
        }
    }

    game_actions_init(&actions, &game, &quests, ui_read_game_choice, stdin);
    srand((unsigned)time(NULL));

    printf("\nИгра запущена!\n");
    printf("Введите MENU для открытия меню или HELP для справки.\n");

    for (;;) {

        char input[NAME_SIZE];

        printf("\n> ");

        if (!ui_read_line(stdin, input, sizeof(input))) {
            break;
        }

        char *start = input;

        while (*start == ' ' || *start == '\t') {
            start++;
        }

        char *end = start + strlen(start);

        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            end--;
        }

        *end = '\0';

        if (strcasecmp(start, "MENU") == 0 ||
            strcasecmp(start, "МЕНЮ") == 0) {
            main_menu(&game, &quests, &actions);
        }
        else if (strcasecmp(start, "HELP") == 0 ||
                 strcasecmp(start, "ПОМОЩЬ") == 0) {
            print_help();
        }
        else if (strcasecmp(start, "EXIT") == 0 ||
                 strcasecmp(start, "ВЫХОД") == 0 ||
                 strcasecmp(start, "e") == 0) {
            printf("\nВыход из игры.\n");
            break;
        }
        else if (start[0] == '\0') {
            continue;
        }
        else {
            printf("\nНеизвестная команда: %s\n", start);
            printf("Введите help для просмотра команд.\n");
            if (!ui_wait_enter()) {
                break;
            }
        }
    }

    ast_file_free(ast);
    free(text);
    quest_list_free(&quests);
    game_free(&game);

    return 0;
}
