
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <limits.h>

#include "scan.h"
#include "parser.h"
#include "script.h"
#include "vm.h"
#include "quest_state.h"
#include "quest_menu.h"
#include "game_actions.h"
#include "quest_loader.h"
#include "save.h"

#define NAME_SIZE 256
#define SAVE_FILE "save.dat"

static int read_line(void *context, char *buffer, size_t size) {
    FILE *input = context;

    if (fgets(buffer, (int)size, input) == NULL) {
        return 0;
    }

    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 1;
}

static int read_number(const char *prompt, int *number) {
    char input[NAME_SIZE];
    char *end;
    long value;

    printf("%s", prompt);

    if (!read_line(stdin, input, sizeof(input))) {
        return 0;
    }

    value = strtol(input, &end, 10);

    while (*end == ' ' || *end == '\t') {
        end++;
    }

    if (end == input || *end != '\0' || value < 0 || value > INT_MAX) {
        printf("Введите неотрицательное целое число.\n");
        return 0;
    }

    *number = (int)value;
    return 1;
}

static int ask_filename(char *buf, size_t size) {
    for (;;) {
        printf("Введите имя файла (или e/exit для выхода): \n");

        if (fgets(buf, (int)size, stdin) == NULL) {
            return 0;
        }

        buf[strcspn(buf, "\r\n")] = '\0';

        char *start = buf;

        while (*start == ' ' || *start == '\t') {
            start++;
        }

        char *end = start + strlen(start);

        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            end--;
        }

        *end = '\0';

        if (start != buf) {
            memmove(buf, start, strlen(start) + 1);
        }

        if (strcasecmp(buf, "e") == 0 || strcasecmp(buf, "exit") == 0) {
            return 0;
        }

        if (buf[0] != '\0') {
            return 1;
        }
    }
}

static char *read_file(FILE *f) {
    if (fseek(f, 0, SEEK_END) != 0) {
        return NULL;
    }

    long file_size = ftell(f);

    if (file_size < 0) {
        return NULL;
    }

    if (fseek(f, 0, SEEK_SET) != 0) {
        return NULL;
    }

    char *text = malloc((size_t)file_size + 1);

    if (text == NULL) {
        return NULL;
    }

    size_t read_size = fread(text, 1, (size_t)file_size, f);

    if (read_size != (size_t)file_size || ferror(f)) {
        free(text);
        return NULL;
    }

    text[read_size] = '\0';
    return text;
}

static const char *token_name(tok_kind kind) {
    static const char *names[] = {
        "ERROR", "INT", "STR", "IDENT", "VAR", "OP",
        "LPAREN", "RPAREN", "LBRACK", "RBRACK", "COLON",
        "EOL", "EOF"
    };

    if (kind < TOK_ERROR || kind > TOK_EOF) {
        return "UNKNOWN";
    }

    return names[kind];
}

static int print_tokens(const char *text) {
    scan_init(text);

    int errors = 0;

    for (;;) {
        token t = scan_next();
        const char *value = t.str != NULL ? t.str : "(нет текста)";

        if (t.kind == TOK_EOL) {
            value = "\\n";
        } else if (t.kind == TOK_EOF) {
            value = "-";
        }

        printf("%3d  %-7s  %s\n", t.line, token_name(t.kind), value);

        if (t.kind == TOK_ERROR) {
            errors++;
        }

        if (t.kind == TOK_EOF) {
            break;
        }
    }

    scan_free();
    printf("\nОк: scanner завершил работу. Ошибок: %d\n", errors);

    return errors > 0 ? 1 : 0;
}

static int run_quest(const char *text) {
    int errors = 0;
    ast_file *ast = parser_parse(text, &errors);

    if (ast == NULL || errors > 0) {
        fprintf(stderr, "Не удалось разобрать структуру квеста.\n");
        parser_free(ast);
        return 1;
    }

    script_file *script = script_parse(ast, &errors);

    if (script == NULL || errors > 0) {
        fprintf(stderr, "Не удалось разобрать команды квеста.\n");
        script_free(script);
        parser_free(ast);
        return 1;
    }

    vm_state state;
    vm_init(&state);

    int success = vm_execute(script, &state, stdout, &errors);

    if (!success || errors > 0) {
        fprintf(stderr, "Во время выполнения квеста произошла ошибка.\n");
    }

    vm_free(&state);
    script_free(script);
    parser_free(ast);

    return success && errors == 0 ? 0 : 1;
}

static int read_quest_name(char *name, size_t size) {
    printf("Название квеста: ");

    if (!read_line(stdin, name, size)) {
        return 0;
    }

    return name[0] != '\0';
}

static void complete_named_quest( game_actions *actions, quest_list *quests, const char *name) {
    quest_progress *quest = quest_find(quests, name);

    if (quest == NULL ||
        quest->status != QUEST_ACTIVE ||
        quest->progress < quest->target) {
        return;
    }

    if (!game_complete_reward(actions, name)) {
        printf("Не удалось выдать награду за квест.\n");
    }
}

static int read_choice(const char *prompt, int min, int max, int *choice) {
    char input[NAME_SIZE];
    char *end;
    long value;

    printf("%s", prompt);

    if (!read_line(stdin, input, sizeof(input))) {
        return 0;
    }

    value = strtol(input, &end, 10);

    while (*end == ' ' || *end == '\t') {
        end++;
    }

    if (end == input || *end != '\0' || value < min || value > max) {
        printf("Некорректный выбор.\n");
        return -1;
    }

    *choice = (int)value;
    return 1;
}

static void print_help(void) {
    printf("\n=== ПОМОЩЬ ===\n");
    printf("MENU  - открыть главное меню\n");
    printf("HELP  - показать эту справку\n");
    printf("EXIT  - выйти из игры\n");
    printf("\nДля просмотра игровых возможностей используйте MENU.\n");
}

static void quests_menu(quest_list *quests, game_state *game) {
    char name[NAME_SIZE];
    int choice;

    for (;;) {
        printf("\n=== КВЕСТЫ ===\n");
        printf("1. Все квесты\n");
        printf("2. Доступные квесты\n");
        printf("3. Активный квест\n");
        printf("4. Отменённые квесты\n");
        printf("5. Начать квест\n");
        printf("6. Прервать квест\n");
        printf("7. Отменить квест\n");
        printf("8. Возобновить отменённый квест\n");
        printf("9. Переключить квест\n");
        printf("10. Добавить прогресс вручную\n");
        printf("0. Назад\n");

        int result = read_choice("Выбор: ", 0, 10, &choice);

        if (result == 0 || choice == 0) {
            return;
        }

        if (result < 0) {
            continue;
        }

        switch (choice) {
            case 1:
                quest_menu_print(stdout, quests);
                break;

            case 2:
                quest_menu_print_status(stdout, quests, QUEST_AVAILABLE);
                break;

            case 3:
                quest_menu_print_active(stdout, quests);
                break;

            case 4:
                quest_menu_print_status(stdout, quests, QUEST_CANCELLED);
                break;

            case 5:
                if (read_quest_name(name, sizeof(name))) {
                    if (quest_start_checked(quests, name, game)) {
                        printf("Квест начат.\n");
                    } else {
                        printf("Не удалось начать квест. Проверьте доступность и требования.\n");
                    }
                }
                break;

            case 6:
                if (read_quest_name(name, sizeof(name))) {
                    if (quest_interrupt(quests, name)) {
                        printf("Квест прерван. Прогресс сохранён.\n");
                    } else {
                        printf("Не удалось прервать квест.\n");
                    }
                }
                break;

            case 7:
                if (read_quest_name(name, sizeof(name))) {
                    if (quest_cancel(quests, name)) {
                        printf("Квест отменён.\n");
                    } else {
                        printf("Не удалось отменить квест.\n");
                    }
                }
                break;

            case 8:
                if (read_quest_name(name, sizeof(name))) {
                    if (quest_resume_checked(quests, name, game)) {
                        printf("Квест возобновлён.\n");
                    } else {
                        printf("Не удалось возобновить квест.\n");
                    }
                }
                break;

            case 9:
                if (read_quest_name(name, sizeof(name))) {
                    if (quest_switch_checked(quests, name, game)) {
                        printf("Квест переключён.\n");
                    } else {
                        printf("Не удалось переключить квест.\n");
                    }
                }
                break;

            case 10: {
                int amount;

                if (read_quest_name(name, sizeof(name)) &&
                    read_number("Количество прогресса: ", &amount)) {
                    if (quest_advance(quests, name, amount)) {
                        printf("Прогресс обновлён.\n");
                    } else {
                        printf("Не удалось изменить прогресс.\n");
                    }
                }
                break;
            }
        }
    }
}

static void actions_menu(game_actions *actions, quest_list *quests) {
    int choice;

    for (;;) {
        quest_progress *key = quest_find(quests, "Ключ");
        quest_progress *guess = quest_find(quests, "Угадай число");

        int key_active = key != NULL && key->status == QUEST_ACTIVE;
        int guess_active = guess != NULL && guess->status == QUEST_ACTIVE;

        printf("\n=== ДЕЙСТВИЯ ===\n");

        /* Сражение доступно всегда. */
        printf("1. Сражаться с крысами\n");

        /* Поиск доступен только после принятия квеста. */
        if (key_active) {
            printf("2. Искать старый ключ\n");
        }

        if (guess_active) {
            printf("3. Угадать число\n");
        }

        printf("0. Назад\n");

        int result = read_choice("Выбор: ", 0, 3, &choice);

        if (result == 0 || choice == 0) {
            return;
        }

        if (result < 0) {
            continue;
        }

        switch (choice) {
            case 1:
                if (game_fight(actions, "Крысы", "Крыса", 20, 0)) {
                    complete_named_quest(actions, quests, "Крысы");
                    printf("Сражение завершено.\n");
                } else {
                    printf("Сражение прервано или недоступно.\n");
                }
                break;

            case 2:
                if (!key_active) {
                    printf("Сначала прими квест «Старый ключ».\n");
                    break;
                }

                if (game_search(actions, "Ключ", "Ключ", 5)) {
                    complete_named_quest(actions, quests, "Ключ");
                    printf("Поиск завершён.\n");
                } else {
                    printf("Поиск прерван или недоступен.\n");
                }
                break;

            case 3:
                if (!guess_active) {
                    printf("Сначала прими квест «Угадай число».\n");
                    break;
                }

                if (game_guess(actions, "Угадай число", 7)) {
                    complete_named_quest(actions, quests, "Угадай число");
                    printf("Попытка завершена.\n");
                } else {
                    printf("Попытка прервана или недоступна.\n");
                }
                break;
        }
    }
}

static void main_menu(game_state *game, quest_list *quests, game_actions *actions) {
    int choice;

    for (;;) {
        printf("\n=== ГЛАВНОЕ МЕНЮ ===\n");
        printf("1. Квесты\n");
        printf("2. Действия\n");
        printf("3. Персонаж\n");
        printf("4. Сохранить игру\n");
        printf("5. Загрузить игру\n");
        printf("0. Назад\n");

        int result = read_choice("Выбор: ", 0, 5, &choice);

        if (result == 0 || choice == 0) {
            return;
        }

        if (result < 0) {
            continue;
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
                break;

            case 4:
                if (game_save(SAVE_FILE, game, quests)) {
                    printf("Игра сохранена в %s.\n", SAVE_FILE);
                } else {
                    printf("Не удалось сохранить игру.\n");
                }
                break;

            case 5:
                if (game_load(SAVE_FILE, game, quests)) {
                    printf("Игра загружена из %s.\n", SAVE_FILE);
                } else {
                    printf("Не удалось загрузить сохранение.\n");
                }
                break;
        }
    }
}

static int game_menu(const char *filename) {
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

        text = read_file(file);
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
            parser_free(ast);
            free(text);
            quest_list_free(&quests);
            game_free(&game);
            return 1;
        }

        int loaded = quest_load_from_ast(&quests, ast);

        if (loaded < 0) {
            fprintf(stderr, "Не удалось загрузить квесты из файла.\n");
            parser_free(ast);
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
    } else {
        if (!quest_add(&quests, "Крысы", 20) ||
            !quest_add(&quests, "Ключ", 1) ||
            !quest_add(&quests, "Угадай число", 1)) {
            quest_list_free(&quests);
            game_free(&game);
            fprintf(stderr, "Не удалось создать начальные квесты.\n");
            return 1;
        }
    }

    game_actions_init(&actions, &game, &quests, read_line, stdin);

        printf("\nИгра запущена!\n");
    printf("Введите MENU для открытия меню или HELP для справки.\n");

    for (;;) {
        char input[NAME_SIZE];

        printf("\n> ");

        if (!read_line(stdin, input, sizeof(input))) {
            break;
        }

        char *start = input;

        while (*start == ' ' || *start == '\t') {
            start++;
        }

        char *end = start + strlen(start);

        while (end > start &&
               (end[-1] == ' ' || end[-1] == '\t')) {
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
                 strcasecmp(start, "ВЫХОД") == 0) {
            printf("Выход из игры.\n");
            break;
        }
        else if (start[0] == '\0') {
            continue;
        }
        else {
            printf("Неизвестная команда: %s\n", start);
            printf("Введите HELP для просмотра команд.\n");
        }
    }

    parser_free(ast);
    free(text);
    quest_list_free(&quests);
    game_free(&game);

    return 0;
}

int main(int argc, char **argv) {
    char filename[NAME_SIZE];
    int scan_mode = 0;

    if (argc > 1 && strcmp(argv[1], "--game") == 0) {
        return game_menu(argc > 2 ? argv[2] : NULL);
    }

    if (argc > 1 && strcmp(argv[1], "--scan") == 0) {
        scan_mode = 1;

        if (argc > 2) {
            snprintf(filename, sizeof(filename), "%s", argv[2]);
        } else {
            fprintf(stderr, "Использование: compile_quest --scan файл\n");
            return 2;
        }
    } else if (argc > 1) {
        snprintf(filename, sizeof(filename), "%s", argv[1]);
    } else {
        if (!ask_filename(filename, sizeof(filename))) {
            return 0;
        }
    }

    FILE *f = fopen(filename, "r");

    while (f == NULL) {
        printf("Не удалось открыть файл: %s\n", filename);
        printf("Попробуйте ещё раз.\n");

        if (!ask_filename(filename, sizeof(filename))) {
            return 0;
        }

        f = fopen(filename, "r");
    }

    char *text = read_file(f);

    if (text == NULL) {
        fprintf(stderr, "Ошибка чтения файла: %s\n", filename);
        fclose(f);
        return 2;
    }

    if (fclose(f) != 0) {
        fprintf(stderr, "Ошибка закрытия файла: %s\n", filename);
        free(text);
        return 2;
    }

    int result = scan_mode ? print_tokens(text) : run_quest(text);

    free(text);
    return result;
}
