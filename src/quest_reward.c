#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "quest_reward.h"
#include "quest_state.h"

static char *copy_text(const char *text) {
    if (text == NULL) {
        return NULL;
    }

    size_t size = strlen(text) + 1;
    char *copy = malloc(size);

    if (copy != NULL) {
        memcpy(copy, text, size);
    }

    return copy;
}

static int read_number(const ast_token *token, int *number) {
    if (token == NULL || token->kind != TOK_INT || token->text == NULL) {
        return 0;
    }

    char *end = NULL;
    long value = strtol(token->text, &end, 10);

    if (end == token->text || *end != '\0' || value < 0 || value > INT_MAX) {
        return 0;
    }

    *number = (int)value;
    return 1;
}

void quest_reward_init(quest_reward *reward) {
    if (reward == NULL) {
        return;
    }

    reward->experience = 0;
    reward->items = NULL;
    reward->items_tail = NULL;
}

void quest_reward_free(quest_reward *reward) {
    if (reward == NULL) {
        return;
    }

    quest_reward_item *item = reward->items;

    while (item != NULL) {
        quest_reward_item *next = item->next;
        free(item->name);
        free(item);
        item = next;
    }

    quest_reward_init(reward);
}

static int add_reward_item(quest_reward *reward, const char *name, int count) {
    if (reward == NULL || name == NULL || name[0] == '\0' || count < 1) {
        return 0;
    }

    quest_reward_item *item = calloc(1, sizeof(*item));

    if (item == NULL) {
        return 0;
    }

    item->name = copy_text(name);

    if (item->name == NULL) {
        free(item);
        return 0;
    }

    item->count = count;

    if (reward->items_tail == NULL) {
        reward->items = item;
    } else {
        reward->items_tail->next = item;
    }

    reward->items_tail = item;
    return 1;
}

int quest_reward_parse(quest_reward *reward, const ast_section *section, int *errors) {
    if (reward == NULL || section == NULL || errors == NULL) {
        return 0;
    }

    quest_reward_free(reward);

    int valid = 1;

    for (const ast_token *token = section->tokens; token != NULL;) {
        if (token->kind == TOK_EOL) {
            token = token->next;
            continue;
        }

        if (token->kind != TOK_IDENT || token->text == NULL) {
            (*errors)++;
            valid = 0;

            while (token != NULL && token->kind != TOK_EOL) {
                token = token->next;
            }

            continue;
        }

        if (strcasecmp(token->text, "experience") == 0) {
            int amount = 0;

            if (!read_number(token->next, &amount) ||
                token->next->next == NULL ||
                token->next->next->kind != TOK_EOL) {
                (*errors)++;
                valid = 0;
            } else {
                reward->experience = amount;
            }
        } else if (strcasecmp(token->text, "item") == 0) {
            const ast_token *name = token->next;
            const ast_token *count_token = name != NULL ? name->next : NULL;
            int count = 0;

            if (name == NULL || name->kind != TOK_STR || name->text == NULL ||
                !read_number(count_token, &count) || count < 1 ||
                count_token->next == NULL || count_token->next->kind != TOK_EOL) {
                (*errors)++;
                valid = 0;
            } else if (!add_reward_item(reward, name->text, count)) {
                quest_reward_free(reward);
                return 0;
            }
        } else {
            (*errors)++;
            valid = 0;
        }

        while (token != NULL && token->kind != TOK_EOL) {
            token = token->next;
        }

        if (token != NULL) {
            token = token->next;
        }
    }

    return valid;
}

static int clone_inventory(game_state *copy, const game_state *original) {
    if (copy == NULL || original == NULL) {
        return 0;
    }

    *copy = *original;
    copy->items = NULL;
    copy->equipped_weapon = NULL;
    copy->equipped_armor = NULL;

    for (const game_item *item = original->items;
         item != NULL; item = item->next) {
        if (item->name == NULL || item->count < 1 ||
            !game_add_item(
                copy, item->name, item->count, item->kind, item->price,
                item->required_level, item->durability,
                item->attack, item->defense, item->heal)) {
            game_free(copy);
            return 0;
        }
    }

    return 1;
}

static int add_reward_from_catalog(
    game_state *game,
    const char *name,
    int count,
    const struct quest_list *catalog
) {
    const quest_item *def = catalog != NULL ? quest_find_item(catalog, name) : NULL;
    const game_item *existing = game_find_item(game, name);

    if (existing != NULL) {
        return game_add_item(
            game, name, count, existing->kind, existing->price,
            existing->required_level, existing->durability,
            existing->attack, existing->defense, existing->heal
        );
    }

    if (def != NULL) {
        return game_add_item(
            game, name, count, def->kind, def->price,
            def->required_level, def->durability,
            def->attack, def->defense, def->heal
        );
    }

    return game_add_item(game, name, count, ITEM_MISC, 0, 0, 0, 0, 0, 0);
}

static int xp_needed_for_level(int level) {
    static const int table[10] = {
        0,
        80,   /* 1 → 2 */
        110,  /* 2 → 3 */
        150,  /* 3 → 4 */
        200,  /* 4 → 5 */
        260,  /* 5 → 6 */
        330,  /* 6 → 7 */
        410,  /* 7 → 8 */
        500,  /* 8 → 9 */
        600   /* 9 → 10 */
    };

    if (level < 1 || level > 9) {
        return 0;
    }

    return table[level];
}

int quest_reward_apply(
    const quest_reward *reward,
    game_state *game,
    const struct quest_list *catalog
) {
    if (reward == NULL || game == NULL || reward->experience < 0 ||
        game->level < 1 || game->level > 10 ||
        game->experience < 0 ||
        game->experience > INT_MAX - reward->experience) {
        return 0;
    }

    game_state copy;

    if (!clone_inventory(&copy, game)) {
        return 0;
    }

    for (const quest_reward_item *item = reward->items;
         item != NULL; item = item->next) {
        if (item->name == NULL || item->name[0] == '\0' ||
            item->count < 1) {
            game_free(&copy);
            return 0;
        }

        if (!add_reward_from_catalog(&copy, item->name, item->count, catalog)) {
            game_free(&copy);
            return 0;
        }
    }

    copy.experience += reward->experience;

    while (copy.level < 10 &&
           copy.experience >= xp_needed_for_level(copy.level)) {
        copy.experience -= xp_needed_for_level(copy.level);
        copy.level++;
        copy.max_health += 15;
        copy.attack += 1;
        copy.defense += 1;
        if (copy.level % 2 == 0) {
            copy.initiative += 1;
        }
        if (copy.level % 3 == 0) {
            copy.luck += 1;
        }
        copy.health = copy.max_health;
        
        printf("\n");
        printf("------НОВЫЙ УРОВЕНЬ: %-2d------\n", copy.level);
        printf("------HP+15  ATK+1  DEF+1------\n");
        printf("\n");
    }

    game_item *old_items = game->items;

    game->items = copy.items;
    game->experience = copy.experience;
    game->level = copy.level;
    game->max_health = copy.max_health;
    game->health = copy.health;
    game->attack = copy.attack;
    game->defense = copy.defense;
    game->initiative = copy.initiative;
    game->luck = copy.luck;

    copy.items = old_items;
    game_free(&copy);

    return 1;
}