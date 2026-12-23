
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

static int finish_do_requirement(quest_progress *quest, quest_action_flags action, const char *target, int count) {
    if (action == QUEST_ACTION_NONE) return 1;
    if (target == NULL) return 0;
    return quest_add_action_requirement(quest, action, target, count);
}

static int parse_do_section(quest_progress *quest, const ast_section *section) {
    if (quest == NULL || section == NULL) {
        return 0;
    }

    quest_action_flags action = QUEST_ACTION_NONE;
    const char *target = NULL;
    int count = 1;
    int has_count = 0;

    const ast_token *token = section->tokens;

    while (token != NULL) {
        if (token->kind == TOK_EOL) {
            token = token->next;
            continue;
        }

        if (token->kind != TOK_IDENT || token->text == NULL ||
            token->next == NULL ||
            (token->next->next != NULL && token->next->next->kind != TOK_EOL)) {
            return 0;
        }

        const ast_token *value = token->next;

        if (strcasecmp(token->text, "action") == 0) {
            if (!finish_do_requirement(quest, action, target, count)) {
                return 0;
            }

            action = QUEST_ACTION_NONE;
            target = NULL;
            count = 1;
            has_count = 0;

            if (value->kind != TOK_IDENT || value->text == NULL) {
                return 0;
            }

            if (strcasecmp(value->text, "fight") == 0) {
                action = QUEST_ACTION_FIGHT;
            } else if (strcasecmp(value->text, "search") == 0) {
                action = QUEST_ACTION_SEARCH;
            } else if (strcasecmp(value->text, "guess") == 0) {
                action = QUEST_ACTION_GUESS;
            } else {
                return 0;
            }
        } else if (strcasecmp(token->text, "target") == 0) {
            if (action == QUEST_ACTION_NONE || target != NULL ||
                value->kind != TOK_STR || value->text == NULL ||
                value->text[0] == '\0') {
                return 0;
            }

            target = value->text;
        } else if (strcasecmp(token->text, "count") == 0) {
            if (action == QUEST_ACTION_NONE || has_count ||
                value->kind != TOK_INT || value->text == NULL) {
                return 0;
            }

            char *end = NULL;
            long parsed = strtol(value->text, &end, 10);

            if (end == value->text || *end != '\0' ||
                parsed < 1 || parsed > INT_MAX) {
                return 0;
            }

            count = (int)parsed;
            has_count = 1;
        } else {
            return 0;
        }

        token = value->next;
        if (token != NULL && token->kind == TOK_EOL) {
            token = token->next;
        }
    }

    return finish_do_requirement(quest, action, target, count);
}

static int finish_catalog_entry(quest_list *list, int monsters,
                                const char *name, const int values[],
                                const int seen[]) {
    if (name == NULL) {
        return 1;
    }

    if (monsters) {
        if (!seen[0] || !seen[1] || !seen[2]) {
            return 0;
        }

        return quest_add_monster(
            list, name, values[0], values[1], values[2]
        );
    }

    if (!seen[0]) {
        return 0;
    }

    return quest_add_item(list, name, values[0]);
}

static int parse_catalog_section(quest_list *list, const ast_section *section, int monsters) {
    if (list == NULL) {
        return 0;
    }

    if (section == NULL) {
        return 1;
    }

    const char *name = NULL;
    int values[3] = {0};
    int seen[3] = {0};

    const ast_token *token = section->tokens;

    while (token != NULL) {
        if (token->kind == TOK_EOL) {
            token = token->next;
            continue;
        }

        if (token->kind != TOK_IDENT || token->text == NULL ||
            token->next == NULL) {
            return 0;
        }

        const ast_token *value = token->next;

        if (value->next != NULL && value->next->kind != TOK_EOL) {
            return 0;
        }

        if (strcasecmp(token->text, "name") == 0) {
            if (value->kind != TOK_STR || value->text == NULL ||
                value->text[0] == '\0') {
                return 0;
            }

            if (!finish_catalog_entry(
                    list, monsters, name, values, seen)) {
                return 0;
            }

            name = value->text;
            values[0] = values[1] = values[2] = 0;
            seen[0] = seen[1] = seen[2] = 0;
        } else {
            int field = -1;

            if (monsters) {
                if (strcasecmp(token->text, "health") == 0) {
                    field = 0;
                } else if (strcasecmp(token->text, "attack") == 0) {
                    field = 1;
                } else if (strcasecmp(token->text, "defense") == 0) {
                    field = 2;
                }
            } else if (strcasecmp(token->text, "price") == 0) {
                field = 0;
            }

            if (name == NULL || field < 0 || seen[field] ||
                value->kind != TOK_INT || value->text == NULL) {
                return 0;
            }

            char *end = NULL;
            long parsed = strtol(value->text, &end, 10);

            if (end == value->text || *end != '\0' ||
                parsed < 0 || parsed > INT_MAX) {
                return 0;
            }

            values[field] = (int)parsed;
            seen[field] = 1;
        }

        token = value->next;

        if (token != NULL && token->kind == TOK_EOL) {
            token = token->next;
        }
    }

    return finish_catalog_entry(list, monsters, name, values, seen);
}

int quest_load_from_ast(quest_list *list, const ast_file *file) {
    if (list == NULL || file == NULL) {
        return -1;
    }

    if (!parse_catalog_section(list, file->monsters, 1) ||
        !parse_catalog_section(list, file->items, 0)) {
        return -1;
    }           

    int count = 0;

    for (const ast_quest *quest = file->quests; quest != NULL; quest = quest->next) {
        const ast_section *info = find_section(quest, "INFO");
        const ast_section *need = find_section(quest, "NEED");
        const ast_section *give = find_section(quest, "GIVE");
        const ast_section *do_section = find_section(quest, "DO");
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
            !parse_do_section(loaded, do_section) ||
            !quest_reward_parse(&loaded->reward, give, &errors) ||
            errors != 0) {
            return -1;
        }

        count++;
    }

    return count;
}
