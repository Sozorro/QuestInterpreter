
#include <stdlib.h>
#include <string.h>
#include <strings.h>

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

static void free_requirements(quest_requirement *requirement) {
    while (requirement != NULL) {
        quest_requirement *next = requirement->next;
        free(requirement->item);
        free(requirement);
        requirement = next;
    }
}

static void free_action_requirements(quest_action_requirement *requirement) {
    while (requirement != NULL) {
        quest_action_requirement *next = requirement->next;
        free(requirement->target);
        free(requirement);
        requirement = next;
    }
}

void quest_list_init(quest_list *list) {
    if (list != NULL) {
        memset(list, 0, sizeof(*list));
    }
}

static void free_monsters(quest_monster *monster) {
    while (monster != NULL) {
        quest_monster *next = monster->next;
        free(monster->name);
        free(monster);
        monster = next;
    }
}

static void free_items(quest_item *item) {
    while (item != NULL) {
        quest_item *next = item->next;
        free(item->name);
        free(item);
        item = next;
    }
}

void quest_list_free(quest_list *list) {
    if (list == NULL) {
        return;
    }

    quest_progress *quest = list->quests;

    while (quest != NULL) {
        quest_progress *next = quest->next;
        free(quest->name);
        quest_reward_free(&quest->reward);
        free_requirements(quest->requirements);
        free_action_requirements(quest->action_requirements);
        free(quest->description);
        free(quest);
        quest = next;
    }

    free_monsters(list->monsters);
    free_items(list->items);

    list->monsters = NULL;
    list->monsters_tail = NULL;
    list->items = NULL;
    list->items_tail = NULL;

    list->quests = NULL;
}

quest_progress *quest_find(quest_list *list, const char *name) {
    if (list == NULL || name == NULL) {
        return NULL;
    }

    for (quest_progress *quest = list->quests; quest != NULL; quest = quest->next) {
        if (quest->name != NULL && strcasecmp(quest->name, name) == 0) {
            return quest;
        }
    }

    return NULL;
}

int quest_set_description(quest_progress *quest, const char *description) {
    if (quest == NULL) {
        return 0;
    }

    if (description == NULL) {
        quest->description = NULL;
        return 1;
    }

    quest->description = copy_text(description);
    return quest->description != NULL;
}

int quest_add(quest_list *list, const char *name, int target) {
    if (list == NULL || name == NULL || name[0] == '\0' || target < 1 ||
        quest_find(list, name) != NULL) {
        return 0;
    }

    quest_progress *quest = calloc(1, sizeof(*quest));

    if (quest == NULL) {
        return 0;
    }

    quest->name = copy_text(name);

    if (quest->name == NULL) {
        free(quest);
        return 0;
    }

    quest->target = target;
    quest->status = QUEST_AVAILABLE;
    quest->repeatable = 0;
    quest_reward_init(&quest->reward);

    quest_progress **tail = &list->quests;

    while (*tail != NULL) {
        tail = &(*tail)->next;
    }

    *tail = quest;
    return 1;
}

int quest_set_repeatable(quest_progress *quest, int repeatable) {
    if (quest == NULL || (repeatable != 0 && repeatable != 1)) {
        return 0;
    }

    quest->repeatable = repeatable;
    return 1;
}

int quest_add_requirement(quest_progress *quest, quest_need_kind kind, quest_compare_kind compare, const char *item, int number, int line) {
    if (quest == NULL || number < 0 || line < 0 ||
        kind < QUEST_NEED_LEVEL || kind > QUEST_NEED_ITEM ||
        compare < QUEST_COMPARE_GREATER_EQUAL ||
        compare > QUEST_COMPARE_LESS ||
        (kind == QUEST_NEED_ITEM && (item == NULL || item[0] == '\0'))) {
        return 0;
    }

    quest_requirement *requirement = calloc(1, sizeof(*requirement));

    if (requirement == NULL) {
        return 0;
    }

    if (item != NULL) {
        requirement->item = copy_text(item);

        if (requirement->item == NULL) {
            free(requirement);
            return 0;
        }
    }

    requirement->kind = kind;
    requirement->compare = compare;
    requirement->number = number;
    requirement->line = line;

    if (quest->requirements_tail == NULL) {
        quest->requirements = requirement;
    } else {
        quest->requirements_tail->next = requirement;
    }

    quest->requirements_tail = requirement;
    return 1;
}

int quest_add_action_requirement(quest_progress *quest, quest_action_flags action, const char *target, int count) {
    if (quest == NULL || target == NULL || target[0] == '\0' ||
        count < 1 ||
        (action != QUEST_ACTION_FIGHT &&
         action != QUEST_ACTION_SEARCH &&
         action != QUEST_ACTION_GUESS)) {
        return 0;
    }

    quest_action_requirement *requirement =
        calloc(1, sizeof(*requirement));

    if (requirement == NULL) {
        return 0;
    }

    requirement->target = copy_text(target);

    if (requirement->target == NULL) {
        free(requirement);
        return 0;
    }

    requirement->action = action;
    requirement->count = count;
    requirement->progress = 0;

    if (quest->action_requirements_tail == NULL) {
        quest->action_requirements = requirement;
    } else {
        quest->action_requirements_tail->next = requirement;
    }

    quest->action_requirements_tail = requirement;

    return 1;
}

int quest_advance_action(quest_list *list, const char *quest_name,
                         quest_action_flags action, const char *target) {
    if (list == NULL || quest_name == NULL ||
        target == NULL || target[0] == '\0') {
        return 0;
    }

    quest_progress *quest = quest_find(list, quest_name);

    if (quest == NULL || quest->status != QUEST_ACTIVE) {
        return 0;
    }

    for (quest_action_requirement *req = quest->action_requirements; req != NULL; req = req->next) {
        if (req->action != action ||
            (action != QUEST_ACTION_GUESS &&
            strcmp(req->target, target) != 0)) {
            continue;
        }

        if (req->progress >= req->count) {
            return 0;
        }

        req->progress++;
        quest->progress++;

        return 1;
    }

    return 0;
}

int quest_add_monster(quest_list *list, const char *name, int health, int attack, int defense, int experience) {
    if (list == NULL || name == NULL || name[0] == '\0' ||
        health < 0 || attack < 0 || defense < 0 || experience < 0 ||
        quest_find_monster(list, name) != NULL) {
        return 0;
    }

    quest_monster *monster = calloc(1, sizeof(*monster));
    if (monster == NULL) {
        return 0;
    }

    monster->name = copy_text(name);
    if (monster->name == NULL) {
        free(monster);
        return 0;
    }

    monster->health = health;
    monster->attack = attack;
    monster->defense = defense;
    monster->experience = experience;

    if (list->monsters_tail == NULL) {
        list->monsters = monster;
    } else {
        list->monsters_tail->next = monster;
    }

    list->monsters_tail = monster;
    return 1;
}

int quest_add_item(
    quest_list *list,
    const char *name,
    item_kind kind,
    int price,
    int required_level,
    int durability,
    int attack,
    int defense,
    int heal
) {
    if (list == NULL || name == NULL || name[0] == '\0' ||
        kind < ITEM_MISC || kind > ITEM_WEAPON ||
        price < 0 || required_level < 0 || durability < 0 ||
        attack < 0 || defense < 0 ||
        quest_find_item(list, name) != NULL) {
        return 0;
    }

    quest_item *item = calloc(1, sizeof(*item));
    if (item == NULL) {
        return 0;
    }

    item->name = copy_text(name);
    if (item->name == NULL) {
        free(item);
        return 0;
    }

    item->kind = kind;
    item->price = price;
    item->required_level = required_level;
    item->durability = durability;
    item->attack = attack;
    item->defense = defense;
    item->heal = heal;

    if (list->items_tail == NULL) {
        list->items = item;
    } else {
        list->items_tail->next = item;
    }

    list->items_tail = item;
    return 1;
}

const quest_monster *quest_find_monster(const quest_list *list, const char *name) {
    if (list == NULL || name == NULL) {
        return NULL;
    }

    for (const quest_monster *monster = list->monsters;
         monster != NULL; monster = monster->next) {
        if (strcasecmp(monster->name, name) == 0) {
            return monster;
        }
    }

    return NULL;
}

const quest_item *quest_find_item(const quest_list *list, const char *name) {
    if (list == NULL || name == NULL) {
        return NULL;
    }

    for (const quest_item *item = list->items;
         item != NULL; item = item->next) {
        if (strcasecmp(item->name, name) == 0) {
            return item;
        }
    }

    return NULL;
}

static int compare_requirement(int value, quest_compare_kind compare, int number) {
    switch (compare) {
        case QUEST_COMPARE_GREATER_EQUAL:
            return value >= number;
        case QUEST_COMPARE_GREATER:
            return value > number;
        case QUEST_COMPARE_EQUAL:
            return value == number;
        case QUEST_COMPARE_NOT_EQUAL:
            return value != number;
        case QUEST_COMPARE_LESS_EQUAL:
            return value <= number;
        case QUEST_COMPARE_LESS:
            return value < number;
        default:
            return 0;
    }
}

int quest_check_requirements(const quest_progress *quest, const game_state *game) {
    if (quest == NULL || game == NULL) {
        return 0;
    }

    for (const quest_requirement *requirement = quest->requirements;
         requirement != NULL; requirement = requirement->next) {
        int value = 0;

        switch (requirement->kind) {
            case QUEST_NEED_LEVEL:
                value = game->level;
                break;
            case QUEST_NEED_HEALTH:
                value = game->health;
                break;
            case QUEST_NEED_ATTACK:
                value = game->attack;
                break;
            case QUEST_NEED_DEFENSE:
                value = game->defense;
                break;
            case QUEST_NEED_ITEM:
                value = game_get_item(game, requirement->item);
                break;
            default:
                return 0;
        }

        if (!compare_requirement(value, requirement->compare, requirement->number)) {
            return 0;
        }
    }

    return 1;
}

int quest_start_checked(quest_list *list, const char *name, const game_state *game) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_AVAILABLE ||
        !quest_check_requirements(quest, game)) {
        return 0;
    }

    
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_start(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_AVAILABLE ||
        quest->requirements != NULL) {
        return 0;
    }

    
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_cancel(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_ACTIVE) {
        return 0;
    }

    quest->status = QUEST_CANCELLED;
    return 1;
}

int quest_resume(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_CANCELLED ||
        quest->requirements != NULL) {
        return 0;
    }

    
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_resume_checked(quest_list *list, const char *name, const game_state *game) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_CANCELLED ||
        !quest_check_requirements(quest, game)) {
        return 0;
    }

    
    quest->status = QUEST_ACTIVE;
    return 1;
}


int quest_advance(quest_list *list, const char *name, int amount) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_ACTIVE || amount < 0 ||
        quest->progress < 0 || quest->progress > quest->target) {
        return 0;
    }

    if (amount > quest->target - quest->progress) {
        quest->progress = quest->target;
    } else {
        quest->progress += amount;
    }

    return 1;
}

int quest_complete(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_ACTIVE ||
        quest->progress < quest->target) {
        return 0;
    }

    if (quest->repeatable) {
        quest->progress = 0;
        quest->status = QUEST_AVAILABLE;
    } else {
        quest->status = QUEST_COMPLETED;
    }

    return 1;
}
