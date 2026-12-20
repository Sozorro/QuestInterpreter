#include "game.h"

#include <stdlib.h>
#include <string.h>

static char *copy_text(const char *text) {
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);

    if (copy != NULL) {
        memcpy(copy, text, size);
    }

    return copy;
}

void game_init(game_state *game) {
    if (game == NULL) {
        return;
    }

    game->level = 1;
    game->experience = 0;
    game->health = 100;
    game->max_health = 100;
    game->attack = 1;
    game->defense = 1;
    game->items = NULL;
}

const game_item *game_find_item(const game_state *game, const char *name) {
    if (game == NULL || name == NULL) {
        return NULL;
    }

    const game_item *item = game->items;

    while (item != NULL) {
        if (strcmp(item->name, name) == 0) {
            return item;
        }

        item = item->next;
    }

    return NULL;
}

int game_get_item(const game_state *game, const char *name) {
    const game_item *item = game_find_item(game, name);

    return item != NULL ? item->count : 0;
}

int game_add_item(game_state *game, const char *name, int count, int damage, int durability) {
    if (game == NULL || name == NULL || name[0] == '\0' ||
        count <= 0 || damage < 0 || durability < 0) {
        return 0;
    }

    game_item *item = game->items;

    while (item != NULL) {
        if (strcmp(item->name, name) == 0) {
            if (item->count > 2147483647 - count) {
                return 0;
            }

            item->count += count;
            item->damage = damage;
            item->durability = durability;
            return 1;
        }

        item = item->next;
    }

    item = calloc(1, sizeof(*item));

    if (item == NULL) {
        return 0;
    }

    item->name = copy_text(name);

    if (item->name == NULL) {
        free(item);
        return 0;
    }

    item->count = count;
    item->damage = damage;
    item->durability = durability;
    item->next = game->items;
    game->items = item;

    return 1;
}

int game_remove_item(game_state *game, const char *name, int count) {
    if (game == NULL || name == NULL || count <= 0) {
        return 0;
    }

    game_item **current = &game->items;

    while (*current != NULL) {
        game_item *item = *current;

        if (strcmp(item->name, name) == 0) {
            if (item->count < count) {
                return 0;
            }

            item->count -= count;

            if (item->count == 0) {
                *current = item->next;
                free(item->name);
                free(item);
            }

            return 1;
        }

        current = &item->next;
    }

    return 0;
}

void game_free(game_state *game) {
    if (game == NULL) {
        return;
    }

    game_item *item = game->items;

    while (item != NULL) {
        game_item *next = item->next;
        free(item->name);
        free(item);
        item = next;
    }

    game->items = NULL;
}