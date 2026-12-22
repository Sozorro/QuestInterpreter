
#include <limits.h>
#include <stdlib.h>
#include <strings.h>
#include <string.h>

#include "quest_loader.h"

static const ast_section *find_section(const ast_quest *quest, const char *name) {
    for (const ast_section *section = quest->sections;
         section != NULL; section = section->next) {
        if (section->name != NULL && strcasecmp(section->name, name) == 0) {
            return section;
        }
    }

    return NULL;
}

static const char *read_quest_description(const ast_section *section) {
    if (section == NULL) {
        return NULL;
    }

    int seen_name = 0;

    for (const ast_token *token = section->tokens; token != NULL; token = token->next) {
        if (token->kind == TOK_STR && token->text != NULL && token->text[0] != '\0') {
            if (seen_name == 0) {
                seen_name = 1;          // первый строковый токен — название, пропускаем
                continue;
            }
            return token->text;         // второй — описание
        }
    }

    return NULL;
}

static const char *read_quest_name(const ast_section *section) {
    if (section == NULL) {
        return NULL;
    }

    for (const ast_token *token = section->tokens;
         token != NULL; token = token->next) {
        if (token->kind == TOK_STR && token->text != NULL && token->text[0] != '\0') {
            return token->text;
        }
    }

    return NULL;
}

static int read_quest_target(const ast_section *section) {
    if (section == NULL) {
        return 1;
    }

    for (const ast_token *token = section->tokens;
         token != NULL; token = token->next) {
        if (token->kind == TOK_IDENT && token->text != NULL &&
            strcasecmp(token->text, "target") == 0) {
            if (token->next == NULL || token->next->kind != TOK_INT ||
                token->next->text == NULL) {
                return -1;
            }

            char *end = NULL;
            long target = strtol(token->next->text, &end, 10);

            if (end == token->next->text || *end != '\0' ||
                target < 1 || target > INT_MAX) {
                return -1;
            }

            return (int)target;
        }
    }

    return 1;
}

static int read_quest_repeatable(const ast_section *section) {
    if (section == NULL) {
        return -1;
    }

    for (const ast_token *token = section->tokens;
         token != NULL; token = token->next) {
        if (token->kind == TOK_IDENT && token->text != NULL &&
            strcasecmp(token->text, "repeatable") == 0) {
            if (token->next == NULL || token->next->kind != TOK_INT ||
                token->next->text == NULL) {
                return -1;
            }

            if (strcmp(token->next->text, "0") == 0) {
                return 0;
            }

            if (strcmp(token->next->text, "1") == 0) {
                return 1;
            }

            return -1;
        }
    }

    return 0;
}

static unsigned read_quest_actions(const ast_section *section) {
    unsigned actions = QUEST_ACTION_NONE;

    if (section == NULL) {
        return actions;
    }

    for (const ast_token *token = section->tokens;
         token != NULL; token = token->next) {
        if (token->kind != TOK_IDENT || token->text == NULL ||
            strcasecmp(token->text, "action") != 0) {
            continue;
        }

        if (token->next == NULL || token->next->kind != TOK_IDENT ||
            token->next->text == NULL) {
            return (unsigned)-1;
        }

        const char *name = token->next->text;

        if (strcasecmp(name, "fight") == 0) {
            actions |= QUEST_ACTION_FIGHT;
        } else if (strcasecmp(name, "search") == 0) {
            actions |= QUEST_ACTION_SEARCH;
        } else if (strcasecmp(name, "guess") == 0) {
            actions |= QUEST_ACTION_GUESS;
        } else {
            return (unsigned)-1;
        }
    }

    return actions;
}

static int parse_comparison(const ast_token *token, quest_compare_kind *compare) {
    if (token == NULL || token->kind != TOK_OP || token->text == NULL) {
        return 0;
    }

    if (strcmp(token->text, ">=") == 0) {
        *compare = QUEST_COMPARE_GREATER_EQUAL;
    } else if (strcmp(token->text, ">") == 0) {
        *compare = QUEST_COMPARE_GREATER;
    } else if (strcmp(token->text, "==") == 0) {
        *compare = QUEST_COMPARE_EQUAL;
    } else if (strcmp(token->text, "!=") == 0) {
        *compare = QUEST_COMPARE_NOT_EQUAL;
    } else if (strcmp(token->text, "<=") == 0) {
        *compare = QUEST_COMPARE_LESS_EQUAL;
    } else if (strcmp(token->text, "<") == 0) {
        *compare = QUEST_COMPARE_LESS;
    } else {
        return 0;
    }

    return 1;
}

static int parse_requirement_line(quest_progress *quest, const ast_token *token) {
    quest_need_kind kind;
    const char *item = NULL;
    const ast_token *value = token->next;
    quest_compare_kind compare;

    if (token->text == NULL) {
        return 0;
    }

    if (strcasecmp(token->text, "level") == 0) {
        kind = QUEST_NEED_LEVEL;
    } else if (strcasecmp(token->text, "health") == 0) {
        kind = QUEST_NEED_HEALTH;
    } else if (strcasecmp(token->text, "attack") == 0) {
        kind = QUEST_NEED_ATTACK;
    } else if (strcasecmp(token->text, "defense") == 0) {
        kind = QUEST_NEED_DEFENSE;
    } else if (strcasecmp(token->text, "item") == 0) {
        kind = QUEST_NEED_ITEM;

        if (value == NULL || value->kind != TOK_STR || value->text == NULL) {
            return 0;
        }

        item = value->text;
        value = value->next;
    } else {
        return 0;
    }

    if (!parse_comparison(value, &compare)) {
        return 0;
    }

    value = value->next;

    if (value == NULL || value->kind != TOK_INT || value->text == NULL) {
        return 0;
    }

    char *end = NULL;
    long parsed = strtol(value->text, &end, 10);

    if (end == value->text || *end != '\0' || parsed < 0 || parsed > INT_MAX) {
        return 0;
    }

    int number = (int)parsed;
    value = value->next;

    if (value != NULL && value->kind != TOK_EOL) {
        return 0;
    }

    return quest_add_requirement(quest, kind, compare, item, number, token->line);
}

static int parse_need_section(quest_progress *quest, const ast_section *section) {
    if (quest == NULL || section == NULL) {
        return 0;
    }

    const ast_token *token = section->tokens;

    while (token != NULL) {
        if (token->kind == TOK_EOL) {
            token = token->next;
            continue;
        }

        if (token->kind != TOK_IDENT ||
            !parse_requirement_line(quest, token)) {
            return 0;
        }

        while (token != NULL && token->kind != TOK_EOL) {
            token = token->next;
        }

        if (token != NULL) {
            token = token->next;
        }
    }

    return 1;
}

int quest_load_from_ast(quest_list *list, const ast_file *file) {
    if (list == NULL || file == NULL) {
        return -1;
    }

    int count = 0;

    for (const ast_quest *quest = file->quests; quest != NULL; quest = quest->next) {
        const ast_section *info = find_section(quest, "INFO");
        const ast_section *need = find_section(quest, "NEED");
        const ast_section *give = find_section(quest, "GIVE");
        const char *name = read_quest_name(info);
        const char *description = read_quest_description(info);
        int target = read_quest_target(info);
        int repeatable = read_quest_repeatable(info);

        unsigned actions = read_quest_actions(info);

        if (name == NULL || target < 1 || repeatable < 0 ||
            actions == (unsigned)-1 ||
            need == NULL || give == NULL) {
            return -1;
        }

        if (name == NULL || target < 1 || repeatable < 0 ||
            need == NULL || give == NULL) {
            return -1;
        }

        if (!quest_add(list, name, target)) {
            return -1;
        }

        quest_progress *loaded = quest_find(list, name);
        int errors = 0;

        if (loaded == NULL ||
            !quest_set_repeatable(loaded, repeatable) ||
            !quest_set_actions(loaded, actions) ||
            !quest_set_description(loaded, description) ||
            !parse_need_section(loaded, need) ||
            !quest_reward_parse(&loaded->reward, give, &errors) ||
            errors != 0) {
            return -1;
        }

        count++;
    }

    return count;
}
