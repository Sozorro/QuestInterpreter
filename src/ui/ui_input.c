#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

#include "ui_input.h"

#define INPUT_SIZE 256

int ui_read_line(FILE *input, char *buffer, size_t size) {
    if (input == NULL || buffer == NULL || size == 0) {
        return 0;
    }

    if (fgets(buffer, (int)size, input) == NULL) {
        return 0;
    }

    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 1;
}

game_input_result ui_read_game_choice(void *context, const char *prompt, int *choice) {
    char input[INPUT_SIZE];
    char *end;
    long value;

    if (choice == NULL || context == NULL) {
        return GAME_INPUT_INVALID;
    }

    printf("%s", prompt);

    if (!ui_read_line(context, input, sizeof(input))) {
        return GAME_INPUT_EOF;
    }

    char *start = input;

    while (*start == ' ' || *start == '\t') {
        start++;
    }

    end = start + strlen(start);

    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
        end--;
    }

    *end = '\0';

    if (strcasecmp(start, "e") == 0 || strcasecmp(start, "exit") == 0) {
        return GAME_INPUT_EXIT;
    }

    if (*start == '\0') {
        printf("Некорректный ввод.\n");
        return GAME_INPUT_INVALID;
    }

    if (strlen(start) == 3)     {
        int code = 0;
        int count = 0;
        int seen = 0;
        int valid = 1;

        for (const char *p = start; *p != '\0'; p++) {
            if (isspace((unsigned char)*p)) {
                continue;
            }

            int key = toupper((unsigned char)*p);
            int key_value;

            switch (key) {
                case 'W': key_value = 0; break;
                case 'A': key_value = 1; break;
                case 'S': key_value = 2; break;
                case 'D': key_value = 3; break;
                default:
                    valid = 0;
                    break;
            }

            if (!valid) {
                break;
            }

            int mask = 1 << key_value;

            if (seen & mask) {
                valid = 0;
                break;
            }

            seen |= mask;
            code = code * 4 + key_value;
            count++;
        }

        if (valid && count == 3) {
            *choice = 64 + code;
            return GAME_INPUT_VALUE;
        }
    }

    value = strtol(start, &end, 10);

    if (end == start || *end != '\0' || value < INT_MIN || value > INT_MAX) {
        printf("Введите корректную последовательность из 3 букв.\n");
        return GAME_INPUT_INVALID;
    }

    *choice = (int)value;
    return GAME_INPUT_VALUE;
}

int ui_read_number(const char *prompt, int *number) {
    char input[INPUT_SIZE];
    char *end;
    long value;

    if (number == NULL) {
        return 0;
    }

    printf("%s", prompt);

    if (!ui_read_line(stdin, input, sizeof(input))) {
        return 0;
    }

    value = strtol(input, &end, 10);

    while (*end == ' ' || *end == '\t') {
        end++;
    }

    if (end == input || *end != '\0' || value < 0 || value > INT_MAX) {
        printf("Введите неотрицательное целое число.\n");
        return 0;
    }

    *number = (int)value;
    return 1;
}

int ui_ask_filename(char *buffer, size_t size) {
    if (buffer == NULL || size == 0) {
        return 0;
    }

    for (;;) {
        printf("\nВведите имя файла (или e/exit для выхода): \n");

        if (!ui_read_line(stdin, buffer, size)) {
            return 0;
        }

        char *start = buffer;

        while (*start == ' ' || *start == '\t') {
            start++;
        }

        char *end = start + strlen(start);

        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            end--;
        }

        *end = '\0';

        if (start != buffer) {
            memmove(buffer, start, strlen(start) + 1);
        }

        if (strcasecmp(buffer, "e") == 0 || strcasecmp(buffer, "exit") == 0) {
            return 0;
        }

        if (buffer[0] != '\0') {
            return 1;
        }
    }
}

int ui_read_choice(const char *prompt, int min, int max, int *choice) {
    char input[INPUT_SIZE];
    char *end;
    long value;

    printf("%s", prompt);

    if (!ui_read_line(stdin, input, sizeof(input))) {
        return 0;
    }

    char *start = input;

    while (*start == ' ' || *start == '\t') {
        start++;
    }

    end = start + strlen(start);

    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
        end--;
    }

    *end = '\0';

    if (strcasecmp(start, "e") == 0 || strcasecmp(start, "exit") == 0) {
        if (choice != NULL) {
            *choice = 0;
        }
        return 0;
    }

    if (*start == '\0') {
        printf("Некорректный выбор.\n");
        return -1;
    }

    value = strtol(start, &end, 10);

    while (*end == ' ' || *end == '\t') {
        end++;
    }

    if (end == start || *end != '\0' || value < min || value > max) {
        printf("Некорректный выбор.\n");
        return -1;
    }

    if (choice != NULL) {
        *choice = (int)value;
    }

    return 1;
}

int ui_wait_enter(void) {
    printf("\nНажмите Enter, чтобы продолжить...");
    char buffer[INPUT_SIZE];
    return ui_read_line(stdin, buffer, sizeof(buffer));
}