
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <limits.h>
#include <time.h>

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

#define CLEAR_SCREEN "\033[2J\033[H"   // очистить экран и вернуть курсор в левый верхний угол

static int read_line(void *context, char *buffer, size_t size) {
    FILE *input = context;

    if (fgets(buffer, (int)size, input) == NULL) {
        return 0;
    }

    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 1;
}

static game_input_result read_game_choice(void *context, const char *prompt, int *choice) {
    char input[NAME_SIZE];
    char *end;
    long value;

    if (choice == NULL) {
        return GAME_INPUT_INVALID;
    }

    printf("%s", prompt);

    if (!read_line(context, input, sizeof(input))) {
        return GAME_INPUT_EOF;
    }

    char *start = input;

    while (*start == ' ' || *start == '\t') {
        start++;
    }

    end = start + strlen(start);

    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
        end--;
    }

    *end = '\0';

    if (strcasecmp(start, "e") == 0 ||
        strcasecmp(start, "exit") == 0) {
        return GAME_INPUT_EXIT;
    }

    if (*start == '\0') {
        printf("Некорректный ввод.\n");
        return GAME_INPUT_INVALID;
    }

    value = strtol(start, &end, 10);

    if (end == start || *end != '\0' ||
        value < INT_MIN || value > INT_MAX) {
        printf("Введите целое число.\n");
        return GAME_INPUT_INVALID;
    }

    *choice = (int)value;
    return GAME_INPUT_VALUE;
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
        printf("\nВведите имя файла (или e/exit для выхода): \n");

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

static int read_choice(const char *prompt, int min, int max, int *choice) {
    char input[NAME_SIZE];
    char *end;
    long value;

    printf("%s", prompt);

    if (!read_line(stdin, input, sizeof(input))) {
        return 0;
    }

    char *start = input;

    while (*start == ' ' || *start == '\t') {
        start++;
    }

    end = start + strlen(start);

    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
        end--;
    }

    *end = '\0';

    if (strcasecmp(start, "e") == 0 || strcasecmp(start, "exit") == 0) {
        if (choice != NULL) {
            *choice = 0;
        }
        return 0;
    }

    if (*start == '\0') {
        printf("Некорректный выбор.\n");
        return -1;
    }

    value = strtol(start, &end, 10);

    while (*end == ' ' || *end == '\t') {
        end++;
    }

    if (end == start || *end != '\0' || value < min || value > max) {
        printf("Некорректный выбор.\n");
        return -1;
    }

    if (choice != NULL) {
        *choice = (int)value;
    }

    return 1;
}

static void print_help(void) {
    printf(CLEAR_SCREEN);
    printf("\n=== ПОМОЩЬ ===\n");
    printf("menu  - открыть главное меню\n");
    printf("help  - показать эту справку\n");
    printf("exit / e  - выйти из игры\n");
    printf("\nДля просмотра игровых возможностей используйте MENU.\n");
}

// Нужна, чтобы сообщение о результате действия не стиралось сразу CLEAR_SCREEN.
static int wait_enter(void) {
    printf("\nНажмите Enter, чтобы продолжить...");
    char buffer[NAME_SIZE];
    return read_line(stdin, buffer, sizeof(buffer));
}

static void quests_menu(quest_list *quests, game_state *game) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);
        printf("\n=== КВЕСТЫ ===\n");
        printf("1. Все квесты\n");
        printf("2. Доступные квесты\n");
        printf("3. Активные квесты\n");
        printf("4. Не выполнено условие\n");
        printf("5. Отменённые квесты\n");
        printf("0. Назад\n");

        int result = read_choice("Выбор: ", 0, 5, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!wait_enter()) {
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
        }

category_view:;
        int count = quest_menu_count_matching(quests, match, ctx);

        if (count == 0) {
            printf("\nКвестов в этой категории нет.\n");

            if (!wait_enter()) {
                return;
            }
            continue;
        }

        quest_menu_print_indexed(stdout, quests, match, ctx);

        int pick;
        int pick_result = read_choice("Квест (0 — назад к категориям): ", 0, count, &pick);

        if (pick_result == 0) {
            continue;
        }

        if (pick_result < 0) {
            if (!wait_enter()) {
                return;
            }
            continue;
        }

        if (pick == 0) {
            continue;
        }

        quest_progress *quest = quest_menu_quest_at_matching(quests, match, ctx, pick);

        if (quest == NULL) {
            continue;
        }

        quest_menu_print_details(stdout, quest, game);

        if (choice == 4) {
            //printf("0. Назад к категориям\n");
            if (!wait_enter()) {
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
        int action_result = read_choice("Выбор: ", 0, action_count, &action);

        if (action_result == 0) {
            continue;
        }

        if (action_result < 0) {
            if (!wait_enter()) {
                return;
            }
            continue;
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

        if (!wait_enter()) { 
            return; 
        }
        printf(CLEAR_SCREEN);
        goto category_view;
    }
}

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


static void actions_menu(game_actions *actions, quest_list *quests) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);

        int search_available = has_active_action(quests, QUEST_ACTION_SEARCH);
        int guess_available = has_active_action(quests, QUEST_ACTION_GUESS);

        printf("\n=== ДЕЙСТВИЯ ===\n");
        printf("1. Сражаться с монстром\n");

        if (search_available) {
            printf("2. Искать ключ\n");
        }

        if (guess_available) {
            printf("3. Угадать число\n");
        }

        printf("0. Назад\n");

        int result = read_choice("Выбор: ", 0, 3, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!wait_enter()) {
                return;
            }
            continue;
        }

        if (choice == 0) {
            return;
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
                int pick_result = read_choice(
                    "Выберите монстра: ", 0, count, &selected);

                if (pick_result == 0) {
                    break;
                }

                if (pick_result < 0) {
                    if (!wait_enter()) {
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

            case 3: {
                if (!guess_available) {
                    printf("Нет активных квестов на угадывание.\n");
                    break;
                }

                int answer;

                if (!get_active_guess_answer(quests, &answer)) {
                    printf("Нет доступного требования с корректным числом от 1 до 10.\n");
                    break;
                }

                if (game_guess(actions, answer)) {
                    printf("Попытка завершена.\n");
                } else {
                    printf("Попытка прервана или недоступна.\n");
                }

                break;
            }
        }

        if (!wait_enter()) {
            return;
        }
    }
}


static void print_catalog_item_details(const quest_item *item) {
    if (item == NULL) {
        return;
    }

    printf("\n=== ОСМОТР ===\n");
    printf("Название: %s\n", item->name);
    printf("Тип: %s\n", item_kind_name(item->kind));
    printf("Цена: %d зол.\n", item->price);

    switch (item->kind) {
        case ITEM_WEAPON:
            printf("Атака: %d\n", item->attack);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            break;
        case ITEM_ARMOR:
            printf("Защита: %d\n", item->defense);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            break;
        case ITEM_POTION:
            printf("Эффект: HP %+d\n", item->heal);
            break;
        default:
            break;
    }
}

static void print_inventory_item_details(const game_state *game, const game_item *item) {
    if (item == NULL) {
        return;
    }

    printf("\n=== ОСМОТР ===\n");
    printf("Название: %s\n", item->name);
    printf("Тип: %s\n", item_kind_name(item->kind));
    printf("Количество: %d\n", item->count);
    printf("Цена: %d зол. (продажа: %d)\n", item->price, item->price / 2);

    switch (item->kind) {
        case ITEM_WEAPON:
            printf("Атака: %d\n", item->attack);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            if (game->equipped_weapon != NULL &&
                strcmp(game->equipped_weapon, item->name) == 0) {
                printf("Статус: экипировано\n");
            } else {
                printf("Статус: в инвентаре\n");
            }
            break;
        case ITEM_ARMOR:
            printf("Защита: %d\n", item->defense);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            if (game->equipped_armor != NULL &&
                strcmp(game->equipped_armor, item->name) == 0) {
                printf("Статус: экипировано\n");
            } else {
                printf("Статус: в инвентаре\n");
            }
            break;
        case ITEM_POTION:
            printf("Эффект: HP %+d\n", item->heal);
            break;
        default:
            break;
    }
}

static void inventory_menu(game_state *game) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);
        printf("\n=== ИНВЕНТАРЬ ===\n");
        printf("Золото: %d\n", game->gold);

        if (game->items == NULL) {
            printf("Пусто.\n");
            printf("0. Назад\n");
            int result = read_choice("Выбор: ", 0, 0, &choice);
            (void)result;
            return;
        }

        int count = 0;
        const game_item *items[64];

        for (const game_item *item = game->items;
             item != NULL && count < 64; item = item->next) {
            items[count] = item;
            int eq = 0;

            if (item->kind == ITEM_WEAPON && game->equipped_weapon != NULL &&
                strcmp(game->equipped_weapon, item->name) == 0) {
                eq = 1;
            }

            if (item->kind == ITEM_ARMOR && game->equipped_armor != NULL &&
                strcmp(game->equipped_armor, item->name) == 0) {
                eq = 1;
            }

            printf("%d. [%s] %s x%d%s\n",
                   count + 1, item_kind_name(item->kind),
                   item->name, item->count, eq ? " [экип.]" : "");
            count++;
        }

        printf("0. Назад\n");

        int result = read_choice("Осмотреть предмет: ", 0, count, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!wait_enter()) {
                return;
            }
            continue;
        }

        if (choice == 0) {
            return;
        }

        const game_item *selected = items[choice - 1];
        print_inventory_item_details(game, selected);

        int action_count = 0;

        if (selected->kind == ITEM_POTION) {
            printf("1. Выпить\n");
            action_count = 1;
        } else if (selected->kind == ITEM_WEAPON) {
            int is_eq = game->equipped_weapon != NULL &&
                        strcmp(game->equipped_weapon, selected->name) == 0;
            if (is_eq) {
                printf("1. Снять\n");
            } else {
                printf("1. Надеть\n");
            }
            action_count = 1;
        } else if (selected->kind == ITEM_ARMOR) {
            int is_eq = game->equipped_armor != NULL &&
                        strcmp(game->equipped_armor, selected->name) == 0;
            if (is_eq) {
                printf("1. Снять\n");
            } else {
                printf("1. Надеть\n");
            }
            action_count = 1;
        }

        printf("0. Назад к списку\n");

        int action;
        int ar = read_choice("Действие: ", 0, action_count, &action);

        if (ar == 0) {
                    continue;
                }

                if (ar < 0) {
                    if (!wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (action == 0) {
                    continue;
                }

        if (selected->kind == ITEM_POTION && action == 1) {
            int before = game->health;

            if (game_use_potion(game, selected->name)) {
                printf("Выпито «%s». HP: %d → %d/%d\n",
                       selected->name, before, game->health, game->max_health);
            } else {
                printf("Не удалось использовать зелье.\n");
            }
        } else if (selected->kind == ITEM_WEAPON && action == 1) {
            int is_eq = game->equipped_weapon != NULL &&
                        strcmp(game->equipped_weapon, selected->name) == 0;

            if (is_eq) {
                if (game_unequip_weapon(game)) {
                    printf("Оружие «%s» снято.\n", selected->name);
                }
            } else if (game_equip_weapon(game, selected->name)) {
                printf("Надето оружие «%s».\n", selected->name);
            } else {
                printf("Не удалось надеть (нужен ур. %d, прочность > 0).\n",
                       selected->required_level);
            }
        } else if (selected->kind == ITEM_ARMOR && action == 1) {
            int is_eq = game->equipped_armor != NULL &&
                        strcmp(game->equipped_armor, selected->name) == 0;

            if (is_eq) {
                if (game_unequip_armor(game)) {
                    printf("Броня «%s» снята.\n", selected->name);
                }
            } else if (game_equip_armor(game, selected->name)) {
                printf("Надета броня «%s».\n", selected->name);
            } else {
                printf("Не удалось надеть (нужен ур. %d, прочность > 0).\n",
                       selected->required_level);
            }
        }

        if (!wait_enter()) {
            return;
        }
    }
}

static void shop_menu(game_state *game, quest_list *quests) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);
        printf("\n=== МАГАЗИН ===\n");
        printf("Золото: %d\n", game->gold);
        printf("1. Купить\n");
        printf("2. Продать\n");
        printf("0. Назад\n");

        int result = read_choice("Выбор: ", 0, 2, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!wait_enter()) {
                return;
            }
            continue;
        }

        if (choice == 0) {
            return;
        }

        if (choice == 1) {
            for (;;) {
                if (quests->items == NULL) {
                    printf("В каталоге нет товаров.\n");
                    if (!wait_enter()) {
                        return;
                    }
                    break;
                }

                printf(CLEAR_SCREEN);
                printf("\n=== КУПИТЬ ===\n");
                printf("Золото: %d\n", game->gold);

                int count = 0;
                const quest_item *list[64];

                for (const quest_item *item = quests->items;
                     item != NULL && count < 64; item = item->next) {
                    list[count] = item;
                    printf("%d. [%s] %s — %d зол.\n",
                           count + 1, item_kind_name(item->kind),
                           item->name, item->price);
                    count++;
                }

                printf("0. Назад\n");

                int pick;
                int pr = read_choice("Осмотреть товар: ", 0, count, &pick);

                if (pr == 0) {
                    break;
                }

                if (pr < 0) {
                    if (!wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (pick == 0) {
                    break;
                }

                const quest_item *item = list[pick - 1];
                print_catalog_item_details(item);
                printf("1. Купить\n");
                printf("0. Назад к списку\n");

                int action;
                int ar = read_choice("Действие: ", 0, 1, &action);

                if (ar == 0) {
                    continue;
                }

                if (ar < 0) {
                    if (!wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (action == 0) {
                    continue;
                }

                if (!game_spend_gold(game, item->price)) {
                    printf("Не хватает золота (нужно %d, есть %d).\n",
                           item->price, game->gold);
                } else if (!game_add_item(
                               game, item->name, 1, item->kind, item->price,
                               item->required_level, item->durability,
                               item->attack, item->defense, item->heal)) {
                    game_add_gold(game, item->price);
                    printf("Не удалось добавить предмет.\n");
                } else {
                    printf("Куплено «%s» за %d. Осталось золота: %d\n",
                           item->name, item->price, game->gold);
                }

                if (!wait_enter()) {
                    return;
                }
            }
        } else if (choice == 2) {
            for (;;) {
                if (game->items == NULL) {
                    printf("Инвентарь пуст.\n");
                    if (!wait_enter()) {
                        return;
                    }
                    break;
                }

                printf(CLEAR_SCREEN);
                printf("\n=== ПРОДАТЬ ===\n");
                printf("Золото: %d\n", game->gold);

                int count = 0;
                const game_item *list[64];

                for (const game_item *item = game->items;
                     item != NULL && count < 64; item = item->next) {
                    list[count] = item;
                    printf("%d. [%s] %s x%d — %d зол. за шт.\n",
                           count + 1, item_kind_name(item->kind),
                           item->name, item->count, item->price / 2);
                    count++;
                }

                printf("0. Назад\n");

                int pick;
                int pr = read_choice("Осмотреть предмет: ", 0, count, &pick);

                if (pr == 0) {
                    break;
                }

                if (pr < 0) {
                    if (!wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (pick == 0) {
                    break;
                }

                const game_item *item = list[pick - 1];
                print_inventory_item_details(game, item);
                printf("1. Продать 1 шт.\n");
                printf("0. Назад к списку\n");

                int action;
                int ar = read_choice("Действие: ", 0, 1, &action);

                if (ar == 0) {
                    continue;
                }

                if (ar < 0) {
                    if (!wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (action == 0) {
                    continue;
                }

                int sell = item->price / 2;
                char name_copy[256];
                snprintf(name_copy, sizeof(name_copy), "%s", item->name);

                if (!game_remove_item(game, name_copy, 1)) {
                    printf("Не удалось продать.\n");
                } else {
                    game_add_gold(game, sell);
                    printf("Продано «%s» за %d. Золото: %d\n",
                           name_copy, sell, game->gold);
                }

                if (!wait_enter()) {
                    return;
                }
            }
        }
    }
}

static void main_menu(game_state *game, quest_list *quests, game_actions *actions) {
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

        int result = read_choice("Выбор: ", 0, 7, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!wait_enter()) {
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
                if (!wait_enter()) {
                    return;
                }
                break;

            case 4:
                inventory_menu(game);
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
                if (!wait_enter()) {
                    return;
                }
                break;

            case 7:
                if (game_load(SAVE_FILE, game, quests)) {
                    printf("Игра загружена из %s.\n", SAVE_FILE);
                } else {
                    printf("Не удалось загрузить сохранение.\n");
                }
                if (!wait_enter()) {
                    return;
                }
                break;
        }
        
        //if (!wait_enter()) {
        //    return;
        //}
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

    game_actions_init(&actions, &game, &quests, read_game_choice, stdin);
    srand((unsigned)time(NULL));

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
            if (!wait_enter()) {
                break;
            }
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
