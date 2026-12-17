#include "storage.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#define STORAGE_LINE_LEN 512
#define STORAGE_FIELDS 14

static int read_logical_line(FILE *fp, char *buf, size_t buf_len, int *truncated) {
    if (fgets(buf, (int)buf_len, fp) == NULL) {
        return 0;
    }
    if (strchr(buf, '\n') == NULL && !feof(fp)) {
        int ch;
        *truncated = 1;
        while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
        }
        return 1;
    }
    *truncated = 0;
    return 1;
}

static int split_pipe(char *line, char **fields, int expected) {
    int count = 0;
    char *cursor = line;
    fields[count++] = cursor;
    while (*cursor != '\0') {
        if (*cursor == '|') {
            if (count == expected) {
                return -1;
            }
            *cursor = '\0';
            fields[count++] = cursor + 1;
        }
        cursor++;
    }
    return count;
}

static int copy_field(char *dest, size_t dest_len, const char *src, const char *label,
                      char *error, size_t error_len);

static int parse_course_fields(char **fields, Course *course, char *error, size_t error_len) {
    int number;
    float rating;
    Department department;
    Semester semester;

    if (!parse_strict_int(fields[0], &number) || number <= 0) {
        str_copy_trunc(error, error_len, "course ID must be a positive whole number");
        return 0;
    }
    course->id = number;

    if (!copy_field(course->code, sizeof course->code, fields[1], "code", error, error_len) ||
        !copy_field(course->title, sizeof course->title, fields[2], "title", error, error_len) ||
        !copy_field(course->instructor.first, sizeof course->instructor.first, fields[3],
                    "first name", error, error_len) ||
        !copy_field(course->instructor.last, sizeof course->instructor.last, fields[4],
                    "last name", error, error_len)) {
        return 0;
    }

    if (!parse_department(fields[5], &department)) {
        str_copy_trunc(error, error_len, "unknown department");
        return 0;
    }
    course->department = department;

    if (!parse_strict_int(fields[6], &course->credits)) {
        str_copy_trunc(error, error_len, "credits must be a whole number");
        return 0;
    }
    if (!parse_strict_float(fields[7], &rating)) {
        str_copy_trunc(error, error_len, "rating must be a number");
        return 0;
    }
    course->rating = rating;
    if (!parse_strict_int(fields[8], &course->capacity)) {
        str_copy_trunc(error, error_len, "capacity must be a whole number");
        return 0;
    }
    if (!parse_strict_int(fields[9], &course->enrolled)) {
        str_copy_trunc(error, error_len, "enrolled must be a whole number");
        return 0;
    }
    if (!parse_semester(fields[10], &semester)) {
        str_copy_trunc(error, error_len, "unknown semester");
        return 0;
    }
    course->semester = semester;
    if (!parse_strict_int(fields[11], &course->year)) {
        str_copy_trunc(error, error_len, "year must be a whole number");
        return 0;
    }
    if (!copy_field(course->location.building, sizeof course->location.building, fields[12],
                    "building", error, error_len) ||
        !copy_field(course->location.room, sizeof course->location.room, fields[13],
                    "room", error, error_len)) {
        return 0;
    }
    return 1;
}

static int copy_field(char *dest, size_t dest_len, const char *src, const char *label,
                      char *error, size_t error_len) {
    if (strlen(src) >= dest_len) {
        snprintf(error, error_len, "%s is too long", label);
        return 0;
    }
    str_copy_trunc(dest, dest_len, src);
    return 1;
}

int storage_load(Catalog *catalog, const char *path, char *error, size_t error_len) {
    FILE *fp;
    Catalog loaded;
    char line[STORAGE_LINE_LEN];
    int line_number = 0;

    if (catalog == NULL || path == NULL) {
        str_copy_trunc(error, error_len, "Missing catalog or path.");
        return -1;
    }

    fp = fopen(path, "r");
    if (fp == NULL) {
        if (errno == ENOENT) {
            str_copy_trunc(error, error_len, "File does not exist.");
            return 1;
        }
        snprintf(error, error_len, "Could not open %s for reading.", path);
        return -1;
    }

    catalog_init(&loaded);

    for (;;) {
        char *fields[STORAGE_FIELDS];
        int field_count;
        int truncated = 0;
        Course course;
        char reason[160];
        CourseStatus status;

        if (!read_logical_line(fp, line, sizeof line, &truncated)) {
            break;
        }
        line_number++;
        if (truncated) {
            snprintf(error, error_len, "Line %d is too long.", line_number);
            fclose(fp);
            catalog_free(&loaded);
            return -1;
        }

        str_trim(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        field_count = split_pipe(line, fields, STORAGE_FIELDS);
        if (field_count != STORAGE_FIELDS) {
            snprintf(error, error_len,
                     "Line %d must have %d fields separated by '|'.",
                     line_number, STORAGE_FIELDS);
            fclose(fp);
            catalog_free(&loaded);
            return -1;
        }

        if (str_equal_ci(fields[0], "id")) {
            continue;
        }

        memset(&course, 0, sizeof course);
        if (!parse_course_fields(fields, &course, reason, sizeof reason)) {
            snprintf(error, error_len, "Line %d: %s.", line_number, reason);
            fclose(fp);
            catalog_free(&loaded);
            return -1;
        }

        status = catalog_add(&loaded, &course);
        if (status != COURSE_OK) {
            char detail[160];
            if (course_validate(&course, detail, sizeof detail) != COURSE_OK) {
                snprintf(error, error_len, "Line %d: %s", line_number, detail);
            } else if (status == COURSE_ERR_DUPLICATE) {
                snprintf(error, error_len,
                         "Line %d: duplicate ID or course code.", line_number);
            } else {
                snprintf(error, error_len, "Line %d: %s",
                         line_number, course_status_message(status));
            }
            fclose(fp);
            catalog_free(&loaded);
            return -1;
        }
    }

    fclose(fp);
    catalog_free(catalog);
    *catalog = loaded;
    str_copy_trunc(error, error_len, "");
    return 0;
}

int storage_save(const Catalog *catalog, const char *path, char *error, size_t error_len) {
    char temporary[520];
    FILE *fp;
    size_t index;

    if (catalog == NULL || path == NULL || path[0] == '\0') {
        str_copy_trunc(error, error_len, "Missing catalog or path.");
        return -1;
    }
    if (strlen(path) + 5 >= sizeof temporary) {
        str_copy_trunc(error, error_len, "The data file path is too long.");
        return -1;
    }

    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    fp = fopen(temporary, "w");
    if (fp == NULL) {
        snprintf(error, error_len, "Could not write %s. Check that the folder exists.", temporary);
        return -1;
    }

    if (fprintf(fp, "# Course catalog. Do not put '|' inside a field.\n") < 0 ||
        fprintf(fp, "id|code|title|first|last|department|credits|rating|capacity|enrolled|semester|year|building|room\n") < 0) {
        fclose(fp);
        remove(temporary);
        str_copy_trunc(error, error_len, "Could not write the data file header.");
        return -1;
    }

    for (index = 0; index < catalog->count; index++) {
        const Course *course = &catalog->items[index];
        int written = fprintf(
            fp,
            "%d|%s|%s|%s|%s|%s|%d|%.2f|%d|%d|%s|%d|%s|%s\n",
            course->id,
            course->code,
            course->title,
            course->instructor.first,
            course->instructor.last,
            department_token(course->department),
            course->credits,
            course->rating,
            course->capacity,
            course->enrolled,
            semester_token(course->semester),
            course->year,
            course->location.building,
            course->location.room);
        if (written < 0) {
            fclose(fp);
            remove(temporary);
            str_copy_trunc(error, error_len, "Could not write a course to the data file.");
            return -1;
        }
    }

    if (fclose(fp) == EOF) {
        remove(temporary);
        str_copy_trunc(error, error_len, "Could not finish writing the data file.");
        return -1;
    }

    remove(path);
    if (rename(temporary, path) != 0) {
        snprintf(error, error_len,
                 "Could not replace %s. The new data is still in %s.", path, temporary);
        return -1;
    }

    str_copy_trunc(error, error_len, "");
    return 0;
}
