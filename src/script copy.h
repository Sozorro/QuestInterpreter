#ifndef SCRIPT_H
#define SCRIPT_H

#include "parser.h"

typedef enum {
    CMD_SAY,
    CMD_SET
} command_kind;

typedef enum {
    NEED_LEVEL,
    NEED_HEALTH,
    NEED_ATTACK,
    NEED_DEFENSE,
    NEED_ITEM
} requirement_kind;

typedef enum {
    COMPARE_GREATER_EQUAL,
    COMPARE_GREATER,
    COMPARE_EQUAL,
    COMPARE_NOT_EQUAL,
    COMPARE_LESS_EQUAL,
    COMPARE_LESS
} compare_kind;

typedef struct script_requirement {
    requirement_kind kind;
    compare_kind compare;
    char *item;
    int number;
    int line;
    struct script_requirement *next;
} script_requirement;

typedef struct script_command {
    command_kind kind;
    int line;
    char *text;
    char *variable;
    int number;
    struct script_command *next;
} script_command;

typedef struct script_quest {
    script_requirement *requirements;
    script_requirement *requirements_tail;
    script_command *commands;
    script_command *commands_tail;
    struct script_quest *next;
} script_quest;

typedef struct script_file {
    script_quest *quests;
    script_quest *quests_tail;
} script_file;

script_file *script_parse(const ast_file *file, int *errors);
void script_free(script_file *file);

#endif