#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "quest_reward.h"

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

    for (const game_item *item = original->items;
         item != NULL; item = item->next) {
        if (item->name == NULL || item->count < 1 ||
            !game_add_item(copy, item->name, item->count,
                           item->damage, item->durability)) {
            game_free(copy);
            return 0;
        }
    }

    return 1;
}

int quest_reward_apply(const quest_reward *reward, game_state *game) {
    if (reward == NULL || game == NULL || reward->experience < 0 ||
        game->level < 1 || game->level > 5 ||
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

        const game_item *existing = game_find_item(&copy, item->name);

        int damage = existing != NULL ? existing->damage : 0;
        int durability = existing != NULL ? existing->durability : 0;

        if (!game_add_item(&copy, item->name, item->count,
                           damage, durability)) {
            game_free(&copy);
            return 0;
        }
    }

    copy.experience += reward->experience;

    while (copy.level < 5 &&
           copy.experience >= copy.level * 100) {
        copy.experience -= copy.level * 100;
        copy.level++;
    }

    game_item *old_items = game->items;

    game->items = copy.items;
    game->experience = copy.experience;
    game->level = copy.level;

    copy.items = old_items;
    game_free(&copy);

    return 1;
}