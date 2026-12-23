#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    token current;
    int errors;
} parser_state;

static parser_state ps;

static const char *quest_section_names[] = {
    "INFO", "NEED", "DO", "GIVE", "END"
};

static const char *file_section_names[] = {
    "MONSTERS", "ITEMS"
};

#define QUEST_SECTION_COUNT 5
#define FILE_SECTION_COUNT 2

static char *copy_text(const char *text) {
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy != NULL) {
        memcpy(copy, text, size);
    }
    return copy;
}

static void parser_error(int line, const char *message) {
    fprintf(stderr, "Строка %d: ошибка parser: %s\n", line, message);
    ps.errors++;
}

static void advance(void) {
    do {
        ps.current = scan_next();
        if (ps.current.kind == TOK_ERROR) {
            fprintf(stderr, "Строка %d: ошибка scanner: %s\n", ps.current.line,
                    ps.current.str != NULL ? ps.current.str : "ошибка");
            ps.errors++;
        }
    } while (ps.current.kind == TOK_ERROR);
}

static void skip_eol(void) {
    while (ps.current.kind == TOK_EOL) {
        advance();
    }
}

static int is_word(const char *word) {
    return ps.current.kind == TOK_IDENT
        && ps.current.str != NULL
        && strcmp(ps.current.str, word) == 0;
}

static void recover_line(void) {
    while (ps.current.kind != TOK_EOL
        && ps.current.kind != TOK_EOF) {
        advance();
    }
    if (ps.current.kind == TOK_EOL) {
        advance();
    }
}

static int expect_line_end(void) {
    if (ps.current.kind == TOK_EOL) {
        advance();
        return 1;
    }
    if (ps.current.kind == TOK_EOF) {
        return 1;
    }
    parser_error(ps.current.line, "после служебной команды ожидался конец строки");
    recover_line();
    return 0;
}

static int expect_word(const char *word) {
    if (!is_word(word)) {
        parser_error(ps.current.line, "неожиданное обозначение");
        return 0;
    }
    advance();
    return 1;
}

static int section_id(const char *name, const char *names[], int count) {
    for (int i = 0; i < count; i++) {
        if (strcmp(name, names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

static ast_quest *new_quest(int line) {
    ast_quest *quest = calloc(1, sizeof(*quest));
    if (quest != NULL) {
        quest->line = line;
    }
    return quest;
}

static ast_section *new_section(const char *name, int line) {
    ast_section *section = calloc(1, sizeof(*section));
    if (section == NULL) {
        return NULL;
    }
    section->name = copy_text(name);
    if (section->name == NULL) {
        free(section);
        return NULL;
    }
    section->line = line;
    return section;
}

static int add_token(ast_section *section, token tok) {
    ast_token *item = calloc(1, sizeof(*item));
    if (item == NULL) {
        return 0;
    }
    item->kind = tok.kind;
    item->line = tok.line;
    item->text = copy_text(tok.str != NULL ? tok.str : "");
    if (item->text == NULL) {
        free(item);
        return 0;
    }
    if (section->tokens_tail == NULL) {
        section->tokens = item;
    } else {
        section->tokens_tail->next = item;
    }
    section->tokens_tail = item;
    return 1;
}

static void add_section(ast_quest *quest, ast_section *section) {
    if (quest->sections_tail == NULL) {
        quest->sections = section;
    } else {
        quest->sections_tail->next = section;
    }
    quest->sections_tail = section;
}

static void add_quest(ast_file *file, ast_quest *quest) {
    if (file->quests_tail == NULL) {
        file->quests = quest;
    } else {
        file->quests_tail->next = quest;
    }
    file->quests_tail = quest;
}


static ast_section *parse_section(const char *names[], int count, int used[]) {
    int line = ps.current.line;

    if (!expect_word("SECTION_BEGIN")) {
        recover_line();
        return NULL;
    }

    if (ps.current.kind != TOK_IDENT || ps.current.str == NULL) {
        parser_error(ps.current.line, "ожидалось имя секции");
        recover_line();
        return NULL;
    }

    int id = section_id(ps.current.str, names, count);

    if (id < 0) {
        parser_error(ps.current.line, "неизвестная секция");
        recover_line();
        return NULL;
    }

    if (used[id]) {
        parser_error(ps.current.line, "секция повторяется");
        recover_line();
        return NULL;
    }

    used[id] = 1;

    ast_section *section = new_section(ps.current.str, line);

    if (section == NULL) {
        parser_error(line, "не удалось выделить память");
        return NULL;
    }

    advance();

    if (!expect_line_end()) {
        free(section->name);
        free(section);
        return NULL;
    }

    /* Читаем содержимое секции до SECTION_END. */
    while (ps.current.kind != TOK_EOF &&
           !is_word("SECTION_END")) {

        if (!add_token(section, ps.current)) {
            parser_error(
                ps.current.line,
                "не удалось выделить память"
            );

            free(section->name);
            free(section);
            return NULL;
        }

        advance();
    }

    if (ps.current.kind == TOK_EOF) {
        parser_error(
            line,
            "секция не закрыта SECTION_END"
        );

        free(section->name);
        free(section);
        return NULL;
    }

    advance(); /* Пропускаем SECTION_END. */

    /* После SECTION_END обязательно должно идти имя. */
    if (ps.current.kind != TOK_IDENT ||
        ps.current.str == NULL) {

        parser_error(
            ps.current.line,
            "после SECTION_END ожидалось имя секции"
        );

        recover_line();

        free(section->name);
        free(section);
        return NULL;
    }

    /* Проверяем совпадение имён. */
    if (strcmp(section->name, ps.current.str) != 0) {
        parser_error(
            ps.current.line,
            "имя закрывающей секции не совпадает с открывающей"
        );

        advance();
        recover_line();

        free(section->name);
        free(section);
        return NULL;
    }

    advance();

    if (!expect_line_end()) {
        free(section->name);
        free(section);
        return NULL;
    }

    return section;
}


static ast_quest *parse_quest(void) {
    int line = ps.current.line;
    if (!expect_word("QUEST_BEGIN")) {
        return NULL;
    }
    if (!expect_line_end()) {
        return NULL;
    }
    ast_quest *quest = new_quest(line);
    if (quest == NULL) {
        parser_error(line, "не удалось выделить память");
        return NULL;
    }

    int used[QUEST_SECTION_COUNT] = {0};
    for (;;) {
        skip_eol();
        if (is_word("QUEST_END")) {
            advance();
            expect_line_end();
            break;
        }
        if (ps.current.kind == TOK_EOF) {
            parser_error(line, "квест не закрыт QUEST_END");
            break;
        }
        
        if (!is_word("SECTION_BEGIN")) {
            parser_error(ps.current.line, "ожидался SECTION_BEGIN");
            recover_line();
            continue;
        }

        ast_section *section = parse_section(quest_section_names, QUEST_SECTION_COUNT, used);

        if (section != NULL) {
            add_section(quest, section);
        }
    }

    for (int i = 0; i < QUEST_SECTION_COUNT; i++) {
        if (!used[i]) {
            parser_error(line, "в квесте отсутствует обязательная секция");
        }
    }
    return quest;
}

ast_file *parser_parse(const char *text, int *errors) {
    ps.errors = 0;
    ast_file *file = calloc(1, sizeof(*file));
    if (file == NULL) {
        if (errors != NULL) {
            *errors = 1;
        }
        return NULL;
    }

    scan_init(text);
    advance();
    skip_eol();
    if (!expect_word("FILE_BEGIN")) {
        parser_error(ps.current.line, "ожидался FILE_BEGIN");
        goto finish;
    }

    expect_line_end();
    int file_sections_used[FILE_SECTION_COUNT] = {0};
    for (;;) {
        skip_eol();
        if (is_word("FILE_END")) {
            advance();
            expect_line_end();
            break;
        }
        if (ps.current.kind == TOK_EOF) {
            parser_error(ps.current.line, "не найден FILE_END");
            break;
        }
        if (!is_word("QUEST_BEGIN")) {
            if (is_word("SECTION_BEGIN")) {
                ast_section *section = parse_section(
                    file_section_names,
                    FILE_SECTION_COUNT,
                    file_sections_used
                );

                if (section != NULL) {
                    if (strcmp(section->name, "MONSTERS") == 0) {
                        file->monsters = section;
                    } else if (strcmp(section->name, "ITEMS") == 0) {
                        file->items = section;
                    }
                }

                continue;
            }
            parser_error(ps.current.line, "ожидался QUEST_BEGIN или FILE_END");
            recover_line();
            continue;
        }
        ast_quest *quest = parse_quest();
        if (quest != NULL) {
            add_quest(file, quest);
        }
    }

    if (ps.current.kind != TOK_EOF) {
        parser_error(ps.current.line, "лишние данные после FILE_END");
    }

finish:
    if (errors != NULL) {
        *errors = ps.errors;
    }

    scan_free();
    return file;
}

static void free_section(ast_section *section) {
    while (section != NULL) {
        ast_section *next_section = section->next;
        ast_token *item = section->tokens;

        while (item != NULL) {
            ast_token *next_item = item->next;
            free(item->text);
            free(item);
            item = next_item;
        }

        free(section->name);
        free(section);
        section = next_section;
    }
}

void parser_free(ast_file *file) {
    if (file == NULL) {
        return;
    }

    ast_quest *quest = file->quests;

    while (quest != NULL) {
        ast_quest *next_quest = quest->next;

        free_section(quest->sections);

        free(quest);
        quest = next_quest;
    }

    free_section(file->monsters);
    free_section(file->items);

    free(file);
}