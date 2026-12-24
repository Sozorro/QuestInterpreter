main.c: 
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
        ast_file_free(ast);
        return 1;
    }

    script_file *script = script_parse(ast, &errors);

    if (script == NULL || errors > 0) {
        fprintf(stderr, "Не удалось разобрать команды квеста.\n");
        script_free(script);
        ast_file_free(ast);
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
    ast_file_free(ast);

    return success && errors == 0 ? 0 : 1;
}

static int match_status(const quest_progress *quest, const void *ctx) {
    if (quest == NULL || ctx == NULL) {
        return 0;
    }

    return quest->status == *(const quest_status *)ctx;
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
    int choice;

    for (;;) {
        printf("\n=== КВЕСТЫ ===\n");
        printf("1. Все квесты\n");
        printf("2. Доступные квесты\n");
        printf("3. Активные квесты\n");
        printf("4. Не выполнено условие\n");
        printf("5. Отменённые квесты\n");
        printf("0. Назад\n");

        int result = read_choice("Выбор: ", 0, 5, &choice);

        if (result == 0 || choice == 0) {
            return;
        }

        if (result < 0) {
            continue;
        }

        quest_match_fn match = NULL;
        const void *ctx = NULL;
        quest_status status = QUEST_AVAILABLE;

        switch (choice) {
            case 1:
                match = match_any;
                break;

            case 2:
                match = match_status;
                status = QUEST_AVAILABLE;
                ctx = &status;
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
        }

        int count = quest_menu_count_matching(quests, match, ctx);

        if (count == 0) {
            printf("Квестов в этой категории нет.\n");
            continue;
        }

        quest_menu_print_indexed(stdout, quests, match, ctx);

        int pick;
        int pick_result = read_choice("Квест (0 — назад к категориям): ", 0, count, &pick);

        if (pick_result == 0 || pick == 0) {
            continue;
        }

        if (pick_result < 0) {
            continue;
        }

        quest_progress *quest = quest_menu_quest_at_matching(quests, match, ctx, pick);

        if (quest == NULL) {
            continue;
        }

        quest_menu_print_details(stdout, quest, game);

        if (choice == 4) {
            printf("0. Назад к категориям\n");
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
        int action_result = read_choice("Выбор: ", 0, action_count, &action);

        if (action_result == 0 || action == 0) {
            continue;
        }

        if (action_result < 0) {
            continue;
        }

        switch (choice) {
            case 1:
                if (quest->status == QUEST_AVAILABLE && action == 1) {
                    if (quest_start_checked(quests, quest->name, game)) {
                        printf("Квест начат.\n");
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
                    if (read_number("Количество прогресса: ", &amount) &&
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
                    printf("Квест начат.\n");
                } else {
                    printf("Не удалось начать квест. Проверьте доступность и требования.\n");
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
                    if (read_number("Количество прогресса: ", &amount) &&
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
    }
}

static int has_active_action(const quest_list *quests, unsigned action_flag) {
    if (quests == NULL) {
        return 0;
    }

    for (const quest_progress *quest = quests->quests;
         quest != NULL; quest = quest->next) {
        if (quest->status == QUEST_ACTIVE &&
            (quest->actions & action_flag) != 0) {
            return 1;
        }
    }

    return 0;
}

static void actions_menu(game_actions *actions, quest_list *quests) {
    int choice;

    for (;;) {
        int search_available = has_active_action(quests, QUEST_ACTION_SEARCH);
        int guess_available  = has_active_action(quests, QUEST_ACTION_GUESS);

        printf("\n=== ДЕЙСТВИЯ ===\n");

        /* Сражение доступно всегда. */
        printf("1. Сражаться с крысами\n");

        /* Поиск доступен только после принятия квеста. */
        if (search_available) {
            printf("2. Искать ключ\n");
        }

        if (guess_available) {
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
                if (game_fight(actions, "Крыса", 1, 0)) {
                    printf("Сражение завершено.\n");
                } else {
                    printf("Сражение прервано или недоступно.\n");
                }
                break;

            case 2:
                if (!search_available) {
                    printf("Нет активных квестов на поиск.\n");
                    break;
                }

                if (game_search(actions, "Ключ", 1)) {
                    printf("Поиск завершён.\n");
                } else {
                    printf("Поиск прерван или недоступен.\n");
                }
                break;

            case 3:
                if (!guess_available) {
                    printf("Нет активных квестов на угадывание.\n");
                    break;
                }

                if (game_guess(actions, 7)) {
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
    } else {
        if (!quest_add(&quests, "Крысы", 20) ||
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
            quest_set_actions(q, QUEST_ACTION_FIGHT);
            q->reward.experience = 150;
            quest_set_description(q, "Уничтожить крыс в подвале.");
        }

        q = quest_find(&quests, "Ключ");
        if (q != NULL) {
            quest_set_actions(q, QUEST_ACTION_SEARCH);
            q->reward.experience = 50;
            quest_set_description(q, "Найти старый ключ от чердака.");
        }

        q = quest_find(&quests, "Угадай число");
        if (q != NULL) {
            quest_set_actions(q, QUEST_ACTION_GUESS);
            q->reward.experience = 50;
            quest_set_description(q, "Угадать число от 1 до 10.");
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

    ast_file_free(ast);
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


Помоги исправить ошибку:  make clean && make && make test
rm -rf build compile_quest
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c main.c -o build/main.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/scan.c -o build/src/scan.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/parser.c -o build/src/parser.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/script.c -o build/src/script.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/game.c -o build/src/game.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/vm.c -o build/src/vm.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/quest_state.c -o build/src/quest_state.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/quest_menu.c -o build/src/quest_menu.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/game_actions.c -o build/src/game_actions.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/quest_loader.c -o build/src/quest_loader.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/save.c -o build/src/save.o
gcc -Isrc -Wall -Wextra -Wpedantic -std=c11 -MMD -MP -c src/quest_reward.c -o build/src/quest_reward.o
gcc -Wall -Wextra -Wpedantic -std=c11 -o compile_quest build/main.o build/src/scan.o build/src/parser.o build/src/script.o build/src/game.o build/src/vm.o build/src/quest_state.o build/src/quest_menu.o build/src/game_actions.o build/src/quest_loader.o build/src/save.o build/src/quest_reward.o
sh tests/run.sh
PASS: first
PASS: unclosed_string
PASS: lone_dollar
PASS: bad_char
PASS: empty_file
PASS: comments_only
PASS: multiple_errors
EOF повторяется правильно
PASS: eof_repeat
Структура файла разобрана правильно
PASS: parser_structure
PASS: missing_file_begin
PASS: missing_file_end
PASS: missing_quest_end
PASS: missing_section
PASS: duplicate_section
PASS: unknown_section
PASS: quest_outside_file
PASS: mismatched_section_end
PASS: missing_section_end_name
Все негативные тесты парсера пройдены
PASS: parser_errors
PASS: valid_commands
PASS: unknown_command
PASS: script_commands
PASS: vm_execute
PASS: vm_execute
PASS: quest_state
PASS: quest_menu
Враг: Крыса. Введите 1 для атаки или 0 для отступления:
Победа!
Прогресс квеста «Крысы»: 1/2
Враг: Крыса. Введите 1 для атаки или 0 для отступления:
Победа!
Прогресс квеста «Крысы»: 2/2
Квест завершён: Крысы
Получено опыта: 100
Угадайте число:
Верно!
Прогресс квеста «Число»: 1/1
Квест завершён: Число
Получено опыта: 50
Введите 1, если нашли, или 0, если нет:
Предмет найден: Ключ.
Прогресс квеста «Поиск»: 1/1
Квест завершён: Поиск
Получено опыта: 50
Получен предмет: Награда x1
Введите 1, если нашли, или 0, если нет:
Ничего не найдено.
PASS: game_actions
PASS: quest_loader
PASS: save_load
PASS: quest_run
FAIL: game_loader
make: *** [Makefile:33: test] Error 1