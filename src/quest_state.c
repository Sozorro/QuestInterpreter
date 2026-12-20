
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

void quest_list_init(quest_list *list) {
    if (list != NULL) {
        list->quests = NULL;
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
        free(quest);
        quest = next;
    }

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

int quest_add_requirement(quest_progress *quest, quest_need_kind kind,
                          quest_compare_kind compare, const char *item,
                          int number, int line) {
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

static void interrupt_active(quest_list *list) {
    for (quest_progress *quest = list->quests; quest != NULL; quest = quest->next) {
        if (quest->status == QUEST_ACTIVE) {
            quest->status = QUEST_INTERRUPTED;
        }
    }
}

int quest_start_checked(quest_list *list, const char *name, const game_state *game) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_AVAILABLE ||
        !quest_check_requirements(quest, game)) {
        return 0;
    }

    interrupt_active(list);
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_start(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_AVAILABLE ||
        quest->requirements != NULL) {
        return 0;
    }

    interrupt_active(list);
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_interrupt(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_ACTIVE) {
        return 0;
    }

    quest->status = QUEST_INTERRUPTED;
    return 1;
}

int quest_cancel(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL ||
        (quest->status != QUEST_ACTIVE && quest->status != QUEST_INTERRUPTED)) {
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

    interrupt_active(list);
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_resume_checked(quest_list *list, const char *name, const game_state *game) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL || quest->status != QUEST_CANCELLED ||
        !quest_check_requirements(quest, game)) {
        return 0;
    }

    interrupt_active(list);
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_switch(quest_list *list, const char *name) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL ||
        (quest->status != QUEST_AVAILABLE &&
         quest->status != QUEST_INTERRUPTED &&
         quest->status != QUEST_CANCELLED) ||
        quest->requirements != NULL) {
        return 0;
    }

    interrupt_active(list);
    quest->status = QUEST_ACTIVE;
    return 1;
}

int quest_switch_checked(quest_list *list, const char *name, const game_state *game) {
    quest_progress *quest = quest_find(list, name);

    if (quest == NULL ||
        (quest->status != QUEST_AVAILABLE &&
         quest->status != QUEST_INTERRUPTED &&
         quest->status != QUEST_CANCELLED) ||
        !quest_check_requirements(quest, game)) {
        return 0;
    }

    interrupt_active(list);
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
