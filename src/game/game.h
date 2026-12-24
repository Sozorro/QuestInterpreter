#ifndef GAME_H
#define GAME_H

typedef enum {
    ITEM_MISC = 0,
    ITEM_POTION,
    ITEM_ARMOR,
    ITEM_WEAPON
} item_kind;

typedef struct game_item {
    char *name;
    item_kind kind;
    int count;
    int price;
    int required_level;
    int durability;
    int attack;
    int defense;
    int heal;
    struct game_item *next;
} game_item;

typedef struct {
    int level;
    int experience;
    int health;
    int max_health;
    int attack;
    int defense;
    int initiative;
    int luck;
    int gold;
    game_item *items;
    char *equipped_weapon;
    char *equipped_armor;
} game_state;

void game_init(game_state *game);
void game_free(game_state *game);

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
);

int game_remove_item(game_state *game, const char *name, int count);
int game_get_item(const game_state *game, const char *name);
const game_item *game_find_item(const game_state *game, const char *name);
game_item *game_find_item_mut(game_state *game, const char *name);

int game_use_potion(game_state *game, const char *name);

int game_equip_weapon(game_state *game, const char *name);
int game_equip_armor(game_state *game, const char *name);
int game_unequip_weapon(game_state *game);
int game_unequip_armor(game_state *game);

int game_effective_attack(const game_state *game);
int game_effective_defense(const game_state *game);

void game_wear_equipment(game_state *game, int wear_weapon, int wear_armor);

const char *item_kind_name(item_kind kind);

int game_add_gold(game_state *game, int amount);
int game_spend_gold(game_state *game, int amount);
int game_xp_to_next(const game_state *game);
int game_add_experience(game_state *game, int experience);

#endif
