#include "history.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BRSH_HISTORY_LIMIT 500

static char *history_entries[BRSH_HISTORY_LIMIT];
static size_t history_count;

int brsh_history_add(const char *line) {
    if (line == NULL) {
        errno = EINVAL;
        return -1;
    }

    const unsigned char *cursor = (const unsigned char *)line;
    while (*cursor != '\0' && isspace(*cursor)) {
        cursor++;
    }
    if (*cursor == '\0') {
        return 0;
    }

    char *copy = strdup(line);
    if (copy == NULL) {
        return -1;
    }

    if (history_count == BRSH_HISTORY_LIMIT) {
        free(history_entries[0]);
        memmove(history_entries, history_entries + 1,
                (BRSH_HISTORY_LIMIT - 1) * sizeof(history_entries[0]));
        history_count--;
    }
    history_entries[history_count++] = copy;
    return 0;
}

int brsh_history_display(void) {
    for (size_t i = 0; i < history_count; i++) {
        if (printf("%4zu  %s\n", i + 1, history_entries[i]) < 0) {
            return 1;
        }
    }
    return ferror(stdout) ? 1 : 0;
}

size_t brsh_history_size(void) {
    return history_count;
}

const char *brsh_history_get(size_t index) {
    if (index >= history_count) {
        return NULL;
    }
    return history_entries[index];
}
