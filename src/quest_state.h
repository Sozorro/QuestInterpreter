
#ifndef QUEST_STATE_H
#define QUEST_STATE_H

#include "game.h"
#include "quest_reward.h"


typedef enum {
    QUEST_ACTION_NONE = 0,
    QUEST_ACTION_FIGHT = 1 << 0,
    QUEST_ACTION_SEARCH = 1 << 1,
    QUEST_ACTION_GUESS = 1 << 2
} quest_action_flags;

typedef enum {
    QUEST_AVAILABLE,
    QUEST_ACTIVE,
    QUEST_CANCELLED,
    QUEST_COMPLETED
} quest_status;

typedef enum {
    QUEST_NEED_LEVEL,
    QUEST_NEED_HEALTH,
    QUEST_NEED_ATTACK,
    QUEST_NEED_DEFENSE,
    QUEST_NEED_ITEM
} quest_need_kind;

typedef enum {
    QUEST_COMPARE_GREATER_EQUAL,
    QUEST_COMPARE_GREATER,
    QUEST_COMPARE_EQUAL,
    QUEST_COMPARE_NOT_EQUAL,
    QUEST_COMPARE_LESS_EQUAL,
    QUEST_COMPARE_LESS
} quest_compare_kind;

typedef struct quest_requirement {
    quest_need_kind kind;
    quest_compare_kind compare;
    char *item;
    int number;
    int line;
    struct quest_requirement *next;
} quest_requirement;

typedef struct quest_action_requirement {
    quest_action_flags action;
    char *target;
    int count;
    int progress;
    struct quest_action_requirement *next;
} quest_action_requirement;

typedef struct quest_monster {
    char *name;
    int health;
    int attack;
    int defense;
    int experience;
    struct quest_monster *next;
} quest_monster;

typedef struct quest_item {
    char *name;
    item_kind kind;
    int price;
    int required_level;
    int durability;
    int attack;
    int defense;
    int heal;
    struct quest_item *next;
} quest_item;

typedef struct quest_progress {
    char *name;
    char *description;
    int progress;
    int target;
    int repeatable;
    quest_status status;
    quest_reward reward;
    quest_requirement *requirements;
    quest_requirement *requirements_tail;
    quest_action_requirement *action_requirements;
    quest_action_requirement *action_requirements_tail;
    struct quest_progress *next;
} quest_progress;

typedef struct quest_list {
    quest_progress *quests;

    quest_monster *monsters;
    quest_monster *monsters_tail;

    quest_item *items;
    quest_item *items_tail;
} quest_list;

void quest_list_init(quest_list *list);
void quest_list_free(quest_list *list);
int quest_add(quest_list *list, const char *name, int target);
int quest_set_repeatable(quest_progress *quest, int repeatable);
quest_progress *quest_find(quest_list *list, const char *name);
int quest_add_requirement(quest_progress *quest, quest_need_kind kind, quest_compare_kind compare, const char *item, int number, int line);
int quest_check_requirements(const quest_progress *quest, const game_state *game);
int quest_start_checked(quest_list *list, const char *name, const game_state *game);
int quest_start(quest_list *list, const char *name);
int quest_cancel(quest_list *list, const char *name);
int quest_resume(quest_list *list, const char *name);
int quest_resume_checked(quest_list *list, const char *name, const game_state *game);
int quest_advance(quest_list *list, const char *name, int amount);
int quest_complete(quest_list *list, const char *name);
int quest_set_description(quest_progress *quest, const char *description);
int quest_add_action_requirement(quest_progress *quest, quest_action_flags action, const char *target, int count);
int quest_advance_action(quest_list *list, const char *quest_name, quest_action_flags action, const char *target);
int quest_add_monster(quest_list *list, const char *name, int health, int attack, int defense, int experience);
int quest_add_item(quest_list *list, const char *name, item_kind kind, int price, int required_level, int durability, int attack, int defense, int heal);
const quest_monster *quest_find_monster(const quest_list *list, const char *name);
const quest_item *quest_find_item(const quest_list *list, const char *name);

#endif
