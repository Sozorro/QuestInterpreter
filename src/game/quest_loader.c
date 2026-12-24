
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

static int finish_do_requirement(quest_progress *quest, quest_action_flags action, const char *target,int count) {
    if (action == QUEST_ACTION_NONE) {
        return 1;
    }

    if (action == QUEST_ACTION_GUESS && target == NULL) {
        target = "*";
    }

    if (target == NULL) {
        return 0;
    }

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

static int finish_monster_entry(quest_list *list, const char *name, const int values[], const int seen[]) {
    if (name == NULL) {
        return 1;
    }

    if (!seen[0] || !seen[1] || !seen[2]) {
        return 0;
    }

    int experience = seen[3] ? values[3] : (values[0] / 5 + values[1]);
    if (experience < 1) {
        experience = 1;
    }

    return quest_add_monster(list, name, values[0], values[1], values[2], experience);
}

static int finish_item_entry(
    quest_list *list,
    const char *name,
    item_kind kind,
    int price,
    int has_price,
    int required_level,
    int durability,
    int attack,
    int defense,
    int heal
) {
    if (name == NULL) {
        return 1;
    }

    if (!has_price) {
        return 0;
    }

    return quest_add_item(
        list, name, kind, price,
        required_level, durability, attack, defense, heal
    );
}

static int parse_item_type(const char *text, item_kind *kind) {
    if (text == NULL || kind == NULL) {
        return 0;
    }

    if (strcasecmp(text, "misc") == 0 || strcasecmp(text, "thing") == 0 ||
        strcasecmp(text, "item") == 0) {
        *kind = ITEM_MISC;
        return 1;
    }

    if (strcasecmp(text, "potion") == 0) {
        *kind = ITEM_POTION;
        return 1;
    }

    if (strcasecmp(text, "armor") == 0) {
        *kind = ITEM_ARMOR;
        return 1;
    }

    if (strcasecmp(text, "weapon") == 0) {
        *kind = ITEM_WEAPON;
        return 1;
    }

    return 0;
}

static int parse_catalog_section(quest_list *list, const ast_section *section, int monsters) {
    if (list == NULL) {
        return 0;
    }

    if (section == NULL) {
        return 1;
    }

    const char *name = NULL;
    int values[4] = {0};
    int seen[4] = {0};

    item_kind kind = ITEM_MISC;
    int price = 0;
    int has_price = 0;
    int required_level = 0;
    int durability = 0;
    int attack = 0;
    int defense = 0;
    int heal = 0;
    int seen_type = 0;
    int seen_level = 0;
    int seen_durability = 0;
    int seen_attack = 0;
    int seen_defense = 0;
    int seen_heal = 0;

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

            if (monsters) {
                if (!finish_monster_entry(list, name, values, seen)) {
                    return 0;
                }
            } else {
                if (!finish_item_entry(list, name, kind, price, has_price,
                        required_level, durability, attack, defense, heal)) {
                    return 0;
                }
            }

            name = value->text;
            values[0] = values[1] = values[2] = values[3] = 0;
            seen[0] = seen[1] = seen[2] = seen[3] = 0;
            kind = ITEM_MISC;
            price = 0;
            has_price = 0;
            required_level = 0;
            durability = 0;
            attack = 0;
            defense = 0;
            heal = 0;
            seen_type = seen_level = seen_durability = 0;
            seen_attack = seen_defense = seen_heal = 0;
        } else if (monsters) {
            int field = -1;

            if (strcasecmp(token->text, "health") == 0) {
                field = 0;
            } else if (strcasecmp(token->text, "attack") == 0) {
                field = 1;
            } else if (strcasecmp(token->text, "defense") == 0) {
                field = 2;
            } else if (strcasecmp(token->text, "experience") == 0 ||
                       strcasecmp(token->text, "exp") == 0 ||
                       strcasecmp(token->text, "xp") == 0) {
                field = 3;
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
        } else if (strcasecmp(token->text, "type") == 0) {
            if (name == NULL || seen_type ||
                (value->kind != TOK_IDENT && value->kind != TOK_STR) ||
                value->text == NULL ||
                !parse_item_type(value->text, &kind)) {
                return 0;
            }

            seen_type = 1;
        } else {
            int *slot = NULL;
            int *flag = NULL;
            int allow_negative = 0;

            if (strcasecmp(token->text, "price") == 0) {
                slot = &price;
                flag = &has_price;
            } else if (strcasecmp(token->text, "level") == 0) {
                slot = &required_level;
                flag = &seen_level;
            } else if (strcasecmp(token->text, "durability") == 0) {
                slot = &durability;
                flag = &seen_durability;
            } else if (strcasecmp(token->text, "attack") == 0) {
                slot = &attack;
                flag = &seen_attack;
            } else if (strcasecmp(token->text, "defense") == 0) {
                slot = &defense;
                flag = &seen_defense;
            } else if (strcasecmp(token->text, "heal") == 0) {
                slot = &heal;
                flag = &seen_heal;
                allow_negative = 1;
            } else {
                return 0;
            }

            if (name == NULL || *flag ||
                value->kind != TOK_INT || value->text == NULL) {
                return 0;
            }

            char *end = NULL;
            long parsed = strtol(value->text, &end, 10);

            if (end == value->text || *end != '\0' ||
                parsed > INT_MAX || parsed < (allow_negative ? INT_MIN : 0)) {
                return 0;
            }

            *slot = (int)parsed;
            *flag = 1;
        }

        token = value->next;

        if (token != NULL && token->kind == TOK_EOL) {
            token = token->next;
        }
    }

    if (monsters) {
        return finish_monster_entry(list, name, values, seen);
    }

    return finish_item_entry(
        list, name, kind, price, has_price,
        required_level, durability, attack, defense, heal
    );
}

static int validate_quest_references(const quest_list *list, const quest_progress *quest) {
    if (list == NULL || quest == NULL) {
        return 0;
    }

    for (const quest_requirement *req = quest->requirements;
         req != NULL; req = req->next) {
        if (req->kind == QUEST_NEED_ITEM &&
            quest_find_item(list, req->item) == NULL) {
            return 0;
        }
    }

    for (const quest_action_requirement *req = quest->action_requirements;
         req != NULL; req = req->next) {
        if (req->action == QUEST_ACTION_FIGHT &&
            quest_find_monster(list, req->target) == NULL) {
            return 0;
        }

        if (req->action == QUEST_ACTION_SEARCH &&
            quest_find_item(list, req->target) == NULL) {
            return 0;
        }
    }

    for (const quest_reward_item *item = quest->reward.items;
         item != NULL; item = item->next) {
        if (quest_find_item(list, item->name) == NULL) {
            return 0;
        }
    }

    return 1;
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
            !quest_set_description(loaded, description) ||
            !parse_need_section(loaded, need) ||
            !parse_do_section(loaded, do_section) ||
            !quest_reward_parse(&loaded->reward, give, &errors) ||
            errors != 0 ||
            !validate_quest_references(list, loaded)) {
            return -1;
        }

        count++;
    }

    return count;
}
