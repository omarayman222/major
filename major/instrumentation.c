#define _CRT_SECURE_NO_WARNINGS
#include "instrumentation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_STACK_DEPTH 256
#define MAX_PATH_LEN    2048
#define MAX_PATHS       2048

typedef struct {
    char path[MAX_PATH_LEN];
    long count;
} PathCount;

static const char *call_stack[MAX_STACK_DEPTH];
static int stack_top = -1;

static FILE *event_fp = NULL;
static FILE *path_fp  = NULL;

static PathCount paths[MAX_PATHS];
static int path_count = 0;

// --- Utility: find or insert path in the paths table ---
static void add_path(const char *path_string) {
    for (int i = 0; i < path_count; i++) {
        if (strcmp(paths[i].path, path_string) == 0) {
            paths[i].count++;
            return;
        }
    }

    if (path_count < MAX_PATHS) {
        strncpy(paths[path_count].path, path_string, MAX_PATH_LEN - 1);
        paths[path_count].path[MAX_PATH_LEN - 1] = '\0';
        paths[path_count].count = 1;
        path_count++;
    } else {
        // If too many unique paths, increase MAX_PATHS or add overflow handling.
    }
}

// --- Utility: build a string representing current call path ---
static void build_current_path(char *out) {
    out[0] = '\0';
    for (int i = 0; i <= stack_top; i++) {
        strcat(out, call_stack[i]);
        if (i != stack_top) strcat(out, "->");
    }
}

// --- Utility: check recursion (ignore recursive call) ---
static int is_recursive_call(const char *func_name) {
    for (int i = 0; i <= stack_top; i++) {
        if (strcmp(call_stack[i], func_name) == 0) {
            return 1;
        }
    }
    return 0;
}

void instr_init(const char *event_log_filename, const char *path_profile_filename) {
    event_fp = fopen(event_log_filename, "w");
    if (!event_fp) {
        printf("ERROR: Cannot open event log file.\n");
        exit(1);
    }

    path_fp = fopen(path_profile_filename, "w");
    if (!path_fp) {
        printf("ERROR: Cannot open path profile file.\n");
        exit(1);
    }

    stack_top = -1;
    path_count = 0;

    fprintf(event_fp, "==== EVENT LOG START ====\n");
}

void instr_shutdown() {
    if (event_fp) {
        fprintf(event_fp, "==== EVENT LOG END ====\n");
        fclose(event_fp);
        event_fp = NULL;
    }

    if (path_fp) {
        fprintf(path_fp, "==== PATH PROFILES ====\n");
        for (int i = 0; i < path_count; i++) {
            fprintf(path_fp, "%s : %ld\n", paths[i].path, paths[i].count);
        }
        fclose(path_fp);
        path_fp = NULL;
    }
}

void instr_enter(const char *func_name) {
    if (!event_fp) return;

    // Ignore recursion as required
    if (is_recursive_call(func_name)) {
        fprintf(event_fp, "RECURSION-IGNORED ENTER %s (already in stack)\n", func_name);
        return;
    }

    const char *caller = (stack_top >= 0) ? call_stack[stack_top] : "<root>";
    fprintf(event_fp, "ENTER %s (caller = %s)\n", func_name, caller);

    // Push to stack
    if (stack_top + 1 < MAX_STACK_DEPTH) {
        stack_top++;
        call_stack[stack_top] = func_name;

        // Record the *current* path profile after entering
        char path_buf[MAX_PATH_LEN];
        build_current_path(path_buf);
        add_path(path_buf);

    } else {
        fprintf(event_fp, "WARNING: Stack overflow ignored for %s\n", func_name);
    }
}

void instr_exit(const char *func_name) {
    if (!event_fp) return;

    // If function exit is for a recursion-ignored function, stack won't contain it at top.
    if (stack_top < 0) {
        fprintf(event_fp, "EXIT %s (WARNING: stack empty)\n", func_name);
        return;
    }

    // Only pop if it matches the top (correct nesting)
    if (strcmp(call_stack[stack_top], func_name) == 0) {
        fprintf(event_fp, "EXIT  %s\n", func_name);
        stack_top--;
    } else {
        // Bad instrumentation usage (missing INSTR_EXIT etc.)
        fprintf(event_fp, "EXIT  %s (WARNING: stack mismatch, top=%s)\n",
                func_name, call_stack[stack_top]);
        // Safer to not pop.
    }
}
