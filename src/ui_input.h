#ifndef UI_INPUT_H
#define UI_INPUT_H

#include <stddef.h>
#include <stdio.h>

#include "game_actions.h"

int ui_read_line(FILE *input, char *buffer, size_t size);
game_input_result ui_read_game_choice(void *context, const char *prompt, int *choice);
int ui_read_number(const char *prompt, int *number);
int ui_ask_filename(char *buffer, size_t size);
int ui_read_choice(const char *prompt, int min, int max, int *choice);
int ui_wait_enter(void);

#endif