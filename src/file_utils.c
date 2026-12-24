#include <stdlib.h>

#include "file_utils.h"

char *file_read_all(FILE *file) {
    if (fseek(file, 0, SEEK_END) != 0) {
        return NULL;
    }

    long file_size = ftell(file);

    if (file_size < 0) {
        return NULL;
    }

    if (fseek(file, 0, SEEK_SET) != 0) {
        return NULL;
    }

    char *text = malloc((size_t)file_size + 1);

    if (text == NULL) {
        return NULL;
    }

    size_t read_size = fread(text, 1, (size_t)file_size, file);

    if (read_size != (size_t)file_size || ferror(file)) {
        free(text);
        return NULL;
    }

    text[read_size] = '\0';
    return text;
}