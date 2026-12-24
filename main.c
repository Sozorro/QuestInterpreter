
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "ui_input.h"
#include "file_utils.h"
#include "game_session.h"
#include "quest_runner.h"
#include "scan_output.h"

#define NAME_SIZE 256

#define CLEAR_SCREEN "\033[2J\033[H"   // очистить экран и вернуть курсор в левый верхний угол

int main(int argc, char **argv) {
    char filename[NAME_SIZE];
    int scan_mode = 0;

    if (argc > 1 && strcmp(argv[1], "--game") == 0) {
        return game_session_run(argc > 2 ? argv[2] : NULL);
    }

    if (argc > 1 && strcmp(argv[1], "--scan") == 0) {
        scan_mode = 1;

        if (argc > 2) {
            snprintf(filename, sizeof(filename), "%s", argv[2]);
        } else {
            fprintf(stderr, "Использование: compile_quest --scan файл\n");
            return 2;
        }
    } else if (argc > 1) {
        snprintf(filename, sizeof(filename), "%s", argv[1]);
    } else {
        if (!ui_ask_filename(filename, sizeof(filename))) {
            return 0;
        }
    }

    FILE *f = fopen(filename, "r");

    while (f == NULL) {
        printf("Не удалось открыть файл: %s\n", filename);
        printf("Попробуйте ещё раз.\n");

        if (!ui_ask_filename(filename, sizeof(filename))) {
            return 0;
        }

        f = fopen(filename, "r");
    }

    char *text = file_read_all(f);

    if (text == NULL) {
        fprintf(stderr, "Ошибка чтения файла: %s\n", filename);
        fclose(f);
        return 2;
    }

    if (fclose(f) != 0) {
        fprintf(stderr, "Ошибка закрытия файла: %s\n", filename);
        free(text);
        return 2;
    }

    int result = scan_mode ? scan_output_print_tokens(text) : quest_runner_run(text);
    free(text);
    return result;
}
