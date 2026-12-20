#include "vm.h"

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

static vm_variable *find_variable(const vm_state *state, const char *name) {
    vm_variable *variable = state->variables;

    while (variable != NULL) {
        if (strcmp(variable->name, name) == 0) {
            return variable;
        }

        variable = variable->next;
    }

    return NULL;
}

static int set_variable(vm_state *state, const char *name, int value) {
    vm_variable *variable = find_variable(state, name);

    if (variable != NULL) {
        variable->value = value;
        return 1;
    }

    variable = calloc(1, sizeof(*variable));

    if (variable == NULL) {
        return 0;
    }

    variable->name = copy_text(name);

    if (variable->name == NULL) {
        free(variable);
        return 0;
    }

    variable->value = value;
    variable->next = state->variables;
    state->variables = variable;

    return 1;
}

static int compare_values(int left, compare_kind compare, int right) {
    switch (compare) {
        case COMPARE_GREATER_EQUAL:
            return left >= right;
        case COMPARE_GREATER:
            return left > right;
        case COMPARE_EQUAL:
            return left == right;
        case COMPARE_NOT_EQUAL:
            return left != right;
        case COMPARE_LESS_EQUAL:
            return left <= right;
        case COMPARE_LESS:
            return left < right;
    }

    return 0;
}

static int check_requirement(const script_requirement *requirement, const game_state *game) {
    int value = 0;

    switch (requirement->kind) {
        case NEED_LEVEL:
            value = game->level;
            break;
        case NEED_HEALTH:
            value = game->health;
            break;
        case NEED_ATTACK:
            value = game->attack;
            break;
        case NEED_DEFENSE:
            value = game->defense;
            break;
        case NEED_ITEM:
            value = game_get_item(game, requirement->item);
            break;
    }

    return compare_values(value, requirement->compare, requirement->number);
}

static int check_requirements(const script_quest *quest, const game_state *game) {
    for (const script_requirement *requirement = quest->requirements;
         requirement != NULL;
         requirement = requirement->next) {
        if (!check_requirement(requirement, game)) {
            return 0;
        }
    }

    return 1;
}

static int execute_command(const script_command *command, vm_state *state, FILE *output) {
    switch (command->kind) {
        case CMD_SAY:
            if (fputs(command->text, output) == EOF || fputc('\n', output) == EOF) {
                return 0;
            }

            return 1;

        case CMD_SET:
            return set_variable(state, command->variable, command->number);
    }

    return 0;
}

void vm_init(vm_state *state) {
    if (state == NULL) {
        return;
    }

    state->variables = NULL;
    game_init(&state->game);
}

int vm_execute(const script_file *script, vm_state *state, FILE *output, int *errors) {
    if (errors == NULL) {
        return 0;
    }

    *errors = 0;

    if (script == NULL || state == NULL || output == NULL) {
        (*errors)++;
        return 0;
    }

    for (const script_quest *quest = script->quests; quest != NULL; quest = quest->next) {
        if (!check_requirements(quest, &state->game)) {
            if (fputs("Условия квеста не выполнены.\n", output) == EOF) {
                (*errors)++;
                return 0;
            }

            continue;
        }

        for (const script_command *command = quest->commands;
             command != NULL;
             command = command->next) {
            if (!execute_command(command, state, output)) {
                (*errors)++;
                return 0;
            }
        }
    }

    return 1;
}

int vm_get(const vm_state *state, const char *name, int *value) {
    if (state == NULL || name == NULL || value == NULL) {
        return 0;
    }

    vm_variable *variable = find_variable(state, name);

    if (variable == NULL) {
        return 0;
    }

    *value = variable->value;
    return 1;
}

void vm_free(vm_state *state) {
    if (state == NULL) {
        return;
    }

    vm_variable *variable = state->variables;

    while (variable != NULL) {
        vm_variable *next = variable->next;
        free(variable->name);
        free(variable);
        variable = next;
    }

    state->variables = NULL;
    game_free(&state->game);
}