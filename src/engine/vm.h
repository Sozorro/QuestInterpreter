#ifndef VM_H
#define VM_H

#include <stdio.h>

#include "game.h"
#include "script.h"

typedef struct vm_variable {
    char *name;
    int value;
    struct vm_variable *next;
} vm_variable;

typedef struct {
    vm_variable *variables;
    game_state game;
} vm_state;

void vm_init(vm_state *state);

int vm_execute(const script_file *script, vm_state *state, FILE *output, int *errors);

int vm_get(const vm_state *state, const char *name, int *value);

void vm_free(vm_state *state);

#endif