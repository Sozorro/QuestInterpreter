#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <limits.h>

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

const char *item_kind_name(item_kind kind) {
    switch (kind) {
        case ITEM_POTION: return "зелье";
        case ITEM_ARMOR:  return "броня";
        case ITEM_WEAPON: return "оружие";
        default:          return "вещь";
    }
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
    game->initiative = 5;
    game->luck = 3;
    game->gold = 50;
    game->items = NULL;
    game->equipped_weapon = NULL;
    game->equipped_armor = NULL;
}

const game_item *game_find_item(const game_state *game, const char *name) {
    if (game == NULL || name == NULL) {
        return NULL;
    }

    for (const game_item *item = game->items; item != NULL; item = item->next) {
        if (strcmp(item->name, name) == 0) {
            return item;
        }
    }

    return NULL;
}

game_item *game_find_item_mut(game_state *game, const char *name) {
    if (game == NULL || name == NULL) {
        return NULL;
    }

    for (game_item *item = game->items; item != NULL; item = item->next) {
        if (strcmp(item->name, name) == 0) {
            return item;
        }
    }

    return NULL;
}

int game_get_item(const game_state *game, const char *name) {
    const game_item *item = game_find_item(game, name);
    return item != NULL ? item->count : 0;
}

int game_add_item(
    game_state *game,
    const char *name,
    int count,
    item_kind kind,
    int price,
    int required_level,
    int durability,
    int attack,
    int defense,
    int heal
) {
    if (game == NULL || name == NULL || name[0] == '\0' || count <= 0 ||
        kind < ITEM_MISC || kind > ITEM_WEAPON ||
        price < 0 || required_level < 0 || durability < 0 ||
        attack < 0 || defense < 0) {
        return 0;
    }

    game_item *item = game->items;

    while (item != NULL) {
        if (strcmp(item->name, name) == 0) {
            if (item->count > 2147483647 - count) {
                return 0;
            }

            item->count += count;
            item->kind = kind;
            item->price = price;
            item->required_level = required_level;
            item->durability = durability;
            item->attack = attack;
            item->defense = defense;
            item->heal = heal;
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
    item->kind = kind;
    item->price = price;
    item->required_level = required_level;
    item->durability = durability;
    item->attack = attack;
    item->defense = defense;
    item->heal = heal;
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
                if (game->equipped_weapon != NULL &&
                    strcmp(game->equipped_weapon, name) == 0) {
                    free(game->equipped_weapon);
                    game->equipped_weapon = NULL;
                }

                if (game->equipped_armor != NULL &&
                    strcmp(game->equipped_armor, name) == 0) {
                    free(game->equipped_armor);
                    game->equipped_armor = NULL;
                }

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

int game_use_potion(game_state *game, const char *name) {
    if (game == NULL || name == NULL) {
        return 0;
    }

    game_item *item = game_find_item_mut(game, name);

    if (item == NULL || item->kind != ITEM_POTION || item->count < 1) {
        return 0;
    }

    int heal = item->heal;
    int new_health = game->health + heal;

    if (new_health > game->max_health) {
        new_health = game->max_health;
    }

    if (new_health < 0) {
        new_health = 0;
    }

    game->health = new_health;
    return game_remove_item(game, name, 1);
}

int game_equip_weapon(game_state *game, const char *name) {
    if (game == NULL || name == NULL) {
        return 0;
    }

    const game_item *item = game_find_item(game, name);

    if (item == NULL || item->kind != ITEM_WEAPON || item->count < 1) {
        return 0;
    }

    if (game->level < item->required_level) {
        return 0;
    }

    if (item->durability < 1) {
        return 0;
    }

    free(game->equipped_weapon);
    game->equipped_weapon = copy_text(name);
    return game->equipped_weapon != NULL;
}

int game_equip_armor(game_state *game, const char *name) {
    if (game == NULL || name == NULL) {
        return 0;
    }

    const game_item *item = game_find_item(game, name);

    if (item == NULL || item->kind != ITEM_ARMOR || item->count < 1) {
        return 0;
    }

    if (game->level < item->required_level) {
        return 0;
    }

    if (item->durability < 1) {
        return 0;
    }

    free(game->equipped_armor);
    game->equipped_armor = copy_text(name);
    return game->equipped_armor != NULL;
}

int game_unequip_weapon(game_state *game) {
    if (game == NULL || game->equipped_weapon == NULL) {
        return 0;
    }

    free(game->equipped_weapon);
    game->equipped_weapon = NULL;
    return 1;
}

int game_unequip_armor(game_state *game) {
    if (game == NULL || game->equipped_armor == NULL) {
        return 0;
    }

    free(game->equipped_armor);
    game->equipped_armor = NULL;
    return 1;
}

int game_effective_attack(const game_state *game) {
    if (game == NULL) {
        return 0;
    }

    int attack = game->attack;

    if (game->equipped_weapon != NULL) {
        const game_item *weapon = game_find_item(game, game->equipped_weapon);

        if (weapon != NULL && weapon->kind == ITEM_WEAPON &&
            weapon->durability > 0 && game->level >= weapon->required_level) {
            attack += weapon->attack;
        }
    }

    return attack;
}

int game_effective_defense(const game_state *game) {
    if (game == NULL) {
        return 0;
    }

    int defense = game->defense;

    if (game->equipped_armor != NULL) {
        const game_item *armor = game_find_item(game, game->equipped_armor);

        if (armor != NULL && armor->kind == ITEM_ARMOR &&
            armor->durability > 0 && game->level >= armor->required_level) {
            defense += armor->defense;
        }
    }

    return defense;
}

static void wear_one(game_state *game, char **slot, const char *label) {
    if (game == NULL || slot == NULL || *slot == NULL) {
        return;
    }

    /* ~1 из 4 ударов */
    if (rand() % 4 != 0) {
        return;
    }

    game_item *item = game_find_item_mut(game, *slot);

    if (item == NULL || item->durability < 1) {
        free(*slot);
        *slot = NULL;
        return;
    }

    item->durability--;
    printf("%s «%s» потеряла прочность: %d\n", label, item->name, item->durability);

    if (item->durability == 0) {
        printf("%s «%s» сломалась!\n", label, item->name);
        free(*slot);
        *slot = NULL;
        game_remove_item(game, item->name, 1);
    }
}

void game_wear_equipment(game_state *game, int wear_weapon, int wear_armor) {
    if (game == NULL) {
        return;
    }

    if (wear_weapon) {
        wear_one(game, &game->equipped_weapon, "Оружие");
    }

    if (wear_armor) {
        wear_one(game, &game->equipped_armor, "Броня");
    }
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

int game_xp_to_next(const game_state *game) {
    if (game == NULL || game->level < 1) {
        return 0;
    }

    if (game->level >= 10) {
        return 0;
    }

    return xp_needed_for_level(game->level);
}

int game_add_experience(game_state *game, int experience) {
    if (game == NULL || experience < 0 || game->level < 1 ||
        game->level > 10 || game->experience < 0 ||
        game->experience > INT_MAX - experience) {
        return 0;
    }

    game->experience += experience;

    while (game->level < 10 &&
           game->experience >= xp_needed_for_level(game->level)) {
        game->experience -= xp_needed_for_level(game->level);
        game->level++;
        game->max_health += 15;
        game->attack += 1;
        game->defense += 1;

        if (game->level % 2 == 0) {
            game->initiative += 1;
        }

        if (game->level % 3 == 0) {
            game->luck += 1;
        }

        game->health = game->max_health;

        printf("\n");
        printf("------НОВЫЙ УРОВЕНЬ: %-2d----\n", game->level);
        printf("------HP+15  ATK+1  DEF+1------\n");
        printf("\n");
    }

    return 1;
}

int game_add_gold(game_state *game, int amount) {
    if (game == NULL || amount < 0) {
        return 0;
    }

    if (game->gold > 2147483647 - amount) {
        return 0;
    }

    game->gold += amount;
    return 1;
}

int game_spend_gold(game_state *game, int amount) {
    if (game == NULL || amount < 0 || game->gold < amount) {
        return 0;
    }

    game->gold -= amount;
    return 1;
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

    free(game->equipped_weapon);
    free(game->equipped_armor);
    game->items = NULL;
    game->equipped_weapon = NULL;
    game->equipped_armor = NULL;
}
