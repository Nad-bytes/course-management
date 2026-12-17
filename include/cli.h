/*
 * cli.h
 * -----
 * Menu interface and command-line interface for the catalog.
 * main.c stays short on purpose: it loads the file, then hands control
 * to either the menu or a single command.
 */

#ifndef CLI_H
#define CLI_H

#include "course.h"

#define COURSE_FIELD_COUNT 13

typedef struct {
    const char *file;
    int help_only;
    int interactive;
    const char *command;
    int sort_desc;
    int has_sort;
    SortField sort_field;
    int has_id;
    int id;
    Course draft;
    int field_set[COURSE_FIELD_COUNT];
    CourseFilter filter;
} ProgramOptions;

int parse_program_options(int argc, char **argv, ProgramOptions *options);
void print_usage(void);
int load_catalog_for_session(Catalog *catalog, const char *path);
int run_interactive_session(Catalog *catalog, const char *path);
int run_command(Catalog *catalog, const ProgramOptions *options);

#endif
