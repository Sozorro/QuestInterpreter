#ifndef GAME_H
#define GAME_H

typedef struct game_item {
    char *name;
    int count;
    int damage;
    int durability;
    struct game_item *next;
} game_item;

typedef struct {
    int level;
    int experience;
    int health;
    int max_health;
    int attack;
    int defense;
    game_item *items;
} game_state;

void game_init(game_state *game);
void game_free(game_state *game);
int game_add_item(game_state *game, const char *name, int count, int damage, int durability);
int game_remove_item(game_state *game, const char *name, int count);
int game_get_item(const game_state *game, const char *name);
const game_item *game_find_item(const game_state *game, const char *name);

#endif