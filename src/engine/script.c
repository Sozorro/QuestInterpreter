#include "script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static char *copy_text(const char *text) {
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);

    if (copy != NULL) {
        memcpy(copy, text, size);
    }

    return copy;
}

static void script_error(int *errors, int line, const char *message) {
    fprintf(stderr, "Ошибка script, строка %d: %s\n", line, message);
    (*errors)++;
}

static int is_word(const ast_token *token, const char *word) {
    return token != NULL &&
           token->kind == TOK_IDENT &&
           strcasecmp(token->text, word) == 0;
}

static const ast_token *skip_eol(const ast_token *token) {
    while (token != NULL && token->kind == TOK_EOL) {
        token = token->next;
    }

    return token;
}

static int is_line_end(const ast_token *token) {
    return token == NULL || token->kind == TOK_EOL;
}

static int expect_line_end(const ast_token **token, int *errors, int line) {
    if (!is_line_end(*token)) {
        script_error(errors, line, "лишние данные после команды");
        return 0;
    }

    if (*token != NULL) {
        *token = (*token)->next;
    }

    return 1;
}

static int parse_number(const ast_token *token, int *number) {
    if (token == NULL || token->kind != TOK_INT) {
        return 0;
    }

    char *end = NULL;
    long value = strtol(token->text, &end, 10);

    if (end == token->text || *end != '\0' ||
        value < -2147483647L - 1 || value > 2147483647L) {
        return 0;
    }

    *number = (int)value;
    return 1;
}

static script_command *new_command(command_kind kind, int line) {
    script_command *command = calloc(1, sizeof(*command));

    if (command != NULL) {
        command->kind = kind;
        command->line = line;
    }

    return command;
}

static void add_command(script_quest *quest, script_command *command) {
    if (quest->commands_tail == NULL) {
        quest->commands = command;
    } else {
        quest->commands_tail->next = command;
    }

    quest->commands_tail = command;
}

static void add_requirement(script_quest *quest, script_requirement *requirement) {
    if (quest->requirements_tail == NULL) {
        quest->requirements = requirement;
    } else {
        quest->requirements_tail->next = requirement;
    }

    quest->requirements_tail = requirement;
}

static int parse_say(const ast_token **token, script_quest *quest, int *errors) {
    int line = (*token)->line;
    *token = (*token)->next;

    if (*token == NULL || (*token)->kind != TOK_STR) {
        script_error(errors, line, "после say ожидается строка");
        return 0;
    }

    script_command *command = new_command(CMD_SAY, line);

    if (command == NULL) {
        script_error(errors, line, "не удалось выделить память");
        return 0;
    }

    command->text = copy_text((*token)->text);

    if (command->text == NULL) {
        free(command);
        script_error(errors, line, "не удалось выделить память");
        return 0;
    }

    *token = (*token)->next;

    if (!expect_line_end(token, errors, line)) {
        free(command->text);
        free(command);
        return 0;
    }

    add_command(quest, command);
    return 1;
}

static int parse_set(const ast_token **token, script_quest *quest, int *errors) {
    int line = (*token)->line;
    *token = (*token)->next;

    if (*token == NULL || (*token)->kind != TOK_VAR) {
        script_error(errors, line, "после set ожидается переменная");
        return 0;
    }

    char *variable = copy_text((*token)->text);

    if (variable == NULL) {
        script_error(errors, line, "не удалось выделить память");
        return 0;
    }

    *token = (*token)->next;

    if (*token == NULL ||
        (*token)->kind != TOK_OP ||
        strcmp((*token)->text, "=") != 0) {
        free(variable);
        script_error(errors, line, "ожидается знак =");
        return 0;
    }

    *token = (*token)->next;

    int number = 0;

    if (!parse_number(*token, &number)) {
        free(variable);
        script_error(errors, line, "после = ожидается целое число");
        return 0;
    }

    script_command *command = new_command(CMD_SET, line);

    if (command == NULL) {
        free(variable);
        script_error(errors, line, "не удалось выделить память");
        return 0;
    }

    command->variable = variable;
    command->number = number;
    *token = (*token)->next;

    if (!expect_line_end(token, errors, line)) {
        free(command->variable);
        free(command);
        return 0;
    }

    add_command(quest, command);
    return 1;
}

static int parse_do_section(const ast_section *section, script_quest *quest, int *errors) {
    const ast_token *token = section->tokens;

    while ((token = skip_eol(token)) != NULL) {
        if (is_word(token, "say")) {
            parse_say(&token, quest, errors);
        } else if (is_word(token, "set")) {
            parse_set(&token, quest, errors);
        } else {
            int line = token->line;
            script_error(errors, line, "неизвестная команда");

            while (token != NULL && token->kind != TOK_EOL) {
                token = token->next;
            }

            if (token != NULL) {
                token = token->next;
            }
        }
    }

    return *errors == 0;
}

static int parse_comparison(const ast_token *token, compare_kind *compare) {
    if (token == NULL || token->kind != TOK_OP) {
        return 0;
    }

    if (strcmp(token->text, ">=") == 0) {
        *compare = COMPARE_GREATER_EQUAL;
    } else if (strcmp(token->text, ">") == 0) {
        *compare = COMPARE_GREATER;
    } else if (strcmp(token->text, "==") == 0) {
        *compare = COMPARE_EQUAL;
    } else if (strcmp(token->text, "!=") == 0) {
        *compare = COMPARE_NOT_EQUAL;
    } else if (strcmp(token->text, "<=") == 0) {
        *compare = COMPARE_LESS_EQUAL;
    } else if (strcmp(token->text, "<") == 0) {
        *compare = COMPARE_LESS;
    } else {
        return 0;
    }

    return 1;
}

static int parse_need_line(const ast_token **token, script_quest *quest, int *errors) {
    int line = (*token)->line;
    requirement_kind kind;
    char *item_name = NULL;

    if (is_word(*token, "level")) {
        kind = NEED_LEVEL;
    } else if (is_word(*token, "health")) {
        kind = NEED_HEALTH;
    } else if (is_word(*token, "attack")) {
        kind = NEED_ATTACK;
    } else if (is_word(*token, "defense")) {
        kind = NEED_DEFENSE;
    } else if (is_word(*token, "item")) {
        kind = NEED_ITEM;
    } else {
        script_error(errors, line, "неизвестное условие");
        return 0;
    }

    *token = (*token)->next;

    if (kind == NEED_ITEM) {
        if (*token == NULL || (*token)->kind != TOK_STR) {
            script_error(errors, line, "после item ожидается название предмета в кавычках");
            return 0;
        }

        item_name = copy_text((*token)->text);

        if (item_name == NULL) {
            script_error(errors, line, "не удалось выделить память");
            return 0;
        }

        *token = (*token)->next;
    }

    compare_kind compare;

    if (!parse_comparison(*token, &compare)) {
        free(item_name);
        script_error(errors, line, "ожидается оператор сравнения");
        return 0;
    }

    *token = (*token)->next;

    int number = 0;

    if (!parse_number(*token, &number) || number < 0) {
        free(item_name);
        script_error(errors, line, "ожидается неотрицательное целое число");
        return 0;
    }

    *token = (*token)->next;

    if (!expect_line_end(token, errors, line)) {
        free(item_name);
        return 0;
    }

    script_requirement *requirement = calloc(1, sizeof(*requirement));

    if (requirement == NULL) {
        free(item_name);
        script_error(errors, line, "не удалось выделить память");
        return 0;
    }

    requirement->kind = kind;
    requirement->compare = compare;
    requirement->item = item_name;
    requirement->number = number;
    requirement->line = line;

    add_requirement(quest, requirement);
    return 1;
}

static int parse_need_section(const ast_section *section, script_quest *quest, int *errors) {
    const ast_token *token = section->tokens;

    while ((token = skip_eol(token)) != NULL) {
        const ast_token *current = token;
        parse_need_line(&token, quest, errors);

        if (token == current) {
            while (token != NULL && token->kind != TOK_EOL) {
                token = token->next;
            }

            if (token != NULL) {
                token = token->next;
            }
        }
    }

    return *errors == 0;
}

void script_free(script_file *file) {
    if (file == NULL) {
        return;
    }

    script_quest *quest = file->quests;

    while (quest != NULL) {
        script_quest *next_quest = quest->next;
        script_command *command = quest->commands;
        script_requirement *requirement = quest->requirements;

        while (command != NULL) {
            script_command *next_command = command->next;
            free(command->text);
            free(command->variable);
            free(command);
            command = next_command;
        }

        while (requirement != NULL) {
            script_requirement *next_requirement = requirement->next;
            free(requirement->item);
            free(requirement);
            requirement = next_requirement;
        }

        free(quest);
        quest = next_quest;
    }

    free(file);
}

script_file *script_parse(const ast_file *file, int *errors) {
    if (errors == NULL) {
        return NULL;
    }

    *errors = 0;

    if (file == NULL) {
        script_error(errors, 0, "не передан AST файла");
        return NULL;
    }

    script_file *result = calloc(1, sizeof(*result));

    if (result == NULL) {
        script_error(errors, 0, "не удалось выделить память");
        return NULL;
    }

    for (const ast_quest *source = file->quests; source != NULL; source = source->next) {
        script_quest *quest = calloc(1, sizeof(*quest));

        if (quest == NULL) {
            script_error(errors, source->line, "не удалось выделить память");
            script_free(result);
            return NULL;
        }

        if (result->quests_tail == NULL) {
            result->quests = quest;
        } else {
            result->quests_tail->next = quest;
        }

        result->quests_tail = quest;

        for (const ast_section *section = source->sections; section != NULL; section = section->next) {
            if (strcasecmp(section->name, "NEED") == 0) {
                parse_need_section(section, quest, errors);
            } else if (strcasecmp(section->name, "DO") == 0) {
                parse_do_section(section, quest, errors);
            }
        }
    }

    if (*errors > 0) {
        script_free(result);
        return NULL;
    }

    return result;
}