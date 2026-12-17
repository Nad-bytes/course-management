#include "course.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SortField g_sort_field = SORT_ID;
static int g_sort_descending = 0;

static const char *const DEPT_LABELS[DEPT_COUNT] = {
    "Computer Science",
    "Mathematics",
    "Physics",
    "Business",
    "Engineering",
    "Literature"
};

static const char *const DEPT_TOKENS[DEPT_COUNT] = {
    "computer_science",
    "mathematics",
    "physics",
    "business",
    "engineering",
    "literature"
};

static const char *const SEMESTER_LABELS[SEMESTER_COUNT] = {
    "Fall",
    "Spring",
    "Summer"
};

static const char *const SEMESTER_TOKENS[SEMESTER_COUNT] = {
    "fall",
    "spring",
    "summer"
};

static const char *const SORT_LABELS[SORT_FIELD_COUNT] = {
    "id",
    "code",
    "title",
    "first",
    "last",
    "department",
    "credits",
    "rating",
    "capacity",
    "enrolled",
    "semester",
    "year",
    "building",
    "room"
};

static int cmp_int(int left, int right) {
    if (left < right) {
        return -1;
    }
    if (left > right) {
        return 1;
    }
    return 0;
}

static int cmp_str(const char *left, const char *right) {
    while (*left != '\0' && *right != '\0') {
        int lch = tolower((unsigned char)*left);
        int rch = tolower((unsigned char)*right);
        if (lch != rch) {
            return lch - rch;
        }
        left++;
        right++;
    }
    return tolower((unsigned char)*left) - tolower((unsigned char)*right);
}

static int cmp_float(float left, float right) {
    float gap = left - right;
    if (gap < 0.0f) {
        gap = -gap;
    }
    if (gap <= 0.001f) {
        return 0;
    }
    return (left < right) ? -1 : 1;
}

static int match_int(int value, CompareOp op, int target) {
    int cmp = cmp_int(value, target);
    switch (op) {
        case CMP_EQ: return cmp == 0;
        case CMP_GT: return cmp > 0;
        case CMP_LT: return cmp < 0;
        case CMP_GE: return cmp >= 0;
        case CMP_LE: return cmp <= 0;
        default: return 0;
    }
}

static int match_float(float value, CompareOp op, float target) {
    int cmp = cmp_float(value, target);
    switch (op) {
        case CMP_EQ: return cmp == 0;
        case CMP_GT: return cmp > 0;
        case CMP_LT: return cmp < 0;
        case CMP_GE: return cmp >= 0;
        case CMP_LE: return cmp <= 0;
        default: return 0;
    }
}

static void set_error(char *error, size_t error_len, const char *message) {
    if (error != NULL && error_len > 0) {
        str_copy_trunc(error, error_len, message);
    }
}

static int is_blank(const char *text) {
    if (text == NULL) {
        return 1;
    }
    while (*text != '\0') {
        if (!isspace((unsigned char)*text)) {
            return 0;
        }
        text++;
    }
    return 1;
}

static int has_forbidden_char(const char *text) {
    while (*text != '\0') {
        unsigned char ch = (unsigned char)*text;
        if (ch == '|' || ch < 32 || ch == 127) {
            return 1;
        }
        text++;
    }
    return 0;
}

static void normalize_key(char *text) {
    char *read;
    char *write = text;
    for (read = text; *read != '\0'; read++) {
        unsigned char ch = (unsigned char)*read;
        if (ch == ' ' || ch == '-') {
            ch = '_';
        }
        if (ch == '_') {
            if (write > text && write[-1] == '_') {
                continue;
            }
            *write++ = '_';
        } else {
            *write++ = (char)tolower(ch);
        }
    }
    *write = '\0';
    while (write > text && write[-1] == '_') {
        write--;
        *write = '\0';
    }
}

static void str_upper(char *text) {
    while (*text != '\0') {
        *text = (char)toupper((unsigned char)*text);
        text++;
    }
}

void str_copy_trunc(char *dest, size_t dest_len, const char *src) {
    char *end;
    if (dest_len == 0) {
        return;
    }
    if (src == NULL) {
        dest[0] = '\0';
        return;
    }
    end = dest + dest_len - 1;
    while (dest < end && *src != '\0') {
        *dest++ = *src++;
    }
    *dest = '\0';
}

void str_trim(char *text) {
    char *start;
    char *end;
    char *write;
    if (text == NULL) {
        return;
    }
    start = text;
    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != text) {
        write = text;
        while (*start != '\0') {
            *write++ = *start++;
        }
        *write = '\0';
    }
    end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
}

int str_equal_ci(const char *left, const char *right) {
    if (left == NULL || right == NULL) {
        return 0;
    }
    while (*left != '\0' && *right != '\0') {
        if (tolower((unsigned char)*left) != tolower((unsigned char)*right)) {
            return 0;
        }
        left++;
        right++;
    }
    return *left == '\0' && *right == '\0';
}

int str_contains_ci(const char *haystack, const char *needle) {
    size_t needle_len;
    const char *cursor;
    if (needle == NULL || needle[0] == '\0') {
        return 1;
    }
    if (haystack == NULL) {
        return 0;
    }
    needle_len = strlen(needle);
    for (cursor = haystack; *cursor != '\0'; cursor++) {
        size_t i;
        for (i = 0; i < needle_len; i++) {
            if (cursor[i] == '\0') {
                return 0;
            }
            if (tolower((unsigned char)cursor[i]) != tolower((unsigned char)needle[i])) {
                break;
            }
        }
        if (i == needle_len) {
            return 1;
        }
    }
    return 0;
}

int parse_strict_int(const char *text, int *out) {
    char *end;
    long value;
    if (text == NULL || out == NULL) {
        return 0;
    }
    while (isspace((unsigned char)*text)) {
        text++;
    }
    if (*text == '\0') {
        return 0;
    }
    errno = 0;
    value = strtol(text, &end, 10);
    if (end == text || errno == ERANGE || value > INT_MAX || value < INT_MIN) {
        return 0;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    if (*end != '\0') {
        return 0;
    }
    *out = (int)value;
    return 1;
}

int parse_strict_float(const char *text, float *out) {
    char *end;
    float value;
    if (text == NULL || out == NULL) {
        return 0;
    }
    while (isspace((unsigned char)*text)) {
        text++;
    }
    if (*text == '\0') {
        return 0;
    }
    errno = 0;
    value = strtof(text, &end);
    if (end == text || errno == ERANGE) {
        return 0;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    if (*end != '\0') {
        return 0;
    }
    if (value != value) {
        return 0;
    }
    *out = value;
    return 1;
}

int parse_compare_op(const char *text, CompareOp *out) {
    char buf[16];
    if (text == NULL || out == NULL) {
        return 0;
    }
    str_copy_trunc(buf, sizeof buf, text);
    str_trim(buf);
    normalize_key(buf);
    if (strcmp(buf, "eq") == 0 || strcmp(buf, "=") == 0 || strcmp(buf, "==") == 0) {
        *out = CMP_EQ;
        return 1;
    }
    if (strcmp(buf, "gt") == 0 || strcmp(buf, ">") == 0) {
        *out = CMP_GT;
        return 1;
    }
    if (strcmp(buf, "lt") == 0 || strcmp(buf, "<") == 0) {
        *out = CMP_LT;
        return 1;
    }
    if (strcmp(buf, "ge") == 0 || strcmp(buf, "gte") == 0 || strcmp(buf, ">=") == 0) {
        *out = CMP_GE;
        return 1;
    }
    if (strcmp(buf, "le") == 0 || strcmp(buf, "lte") == 0 || strcmp(buf, "<=") == 0) {
        *out = CMP_LE;
        return 1;
    }
    return 0;
}

static int peel_symbol_op(const char **text, CompareOp *op) {
    const char *p = *text;
    if (p[0] == '>' && p[1] == '=') {
        *op = CMP_GE;
        *text = p + 2;
        return 1;
    }
    if (p[0] == '<' && p[1] == '=') {
        *op = CMP_LE;
        *text = p + 2;
        return 1;
    }
    if (p[0] == '=' && p[1] == '=') {
        *op = CMP_EQ;
        *text = p + 2;
        return 1;
    }
    if (p[0] == '>') {
        *op = CMP_GT;
        *text = p + 1;
        return 1;
    }
    if (p[0] == '<') {
        *op = CMP_LT;
        *text = p + 1;
        return 1;
    }
    if (p[0] == '=') {
        *op = CMP_EQ;
        *text = p + 1;
        return 1;
    }
    return 0;
}

int parse_number_constraint_int(const char *text, CompareOp *op, int *out) {
    const char *cursor;
    if (text == NULL || op == NULL || out == NULL) {
        return 0;
    }
    cursor = text;
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    if (*cursor == '\0') {
        return 0;
    }
    if (!peel_symbol_op(&cursor, op)) {
        char word[32];
        size_t length = 0;
        const char *word_start = cursor;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor) && length + 1 < sizeof word) {
            word[length++] = *cursor++;
        }
        word[length] = '\0';
        if (parse_compare_op(word, op) && *cursor != '\0') {
            /* The operator was a word such as "ge", and the number follows it. */
        } else {
            *op = CMP_EQ;
            cursor = word_start;
        }
    }
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    return parse_strict_int(cursor, out);
}

int parse_number_constraint_float(const char *text, CompareOp *op, float *out) {
    const char *cursor;
    if (text == NULL || op == NULL || out == NULL) {
        return 0;
    }
    cursor = text;
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    if (*cursor == '\0') {
        return 0;
    }
    if (!peel_symbol_op(&cursor, op)) {
        char word[32];
        size_t length = 0;
        const char *word_start = cursor;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor) && length + 1 < sizeof word) {
            word[length++] = *cursor++;
        }
        word[length] = '\0';
        if (parse_compare_op(word, op) && *cursor != '\0') {
            /* Word operator, number still to come. */
        } else {
            *op = CMP_EQ;
            cursor = word_start;
        }
    }
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    return parse_strict_float(cursor, out);
}

const char *department_name(Department department) {
    if (department < 0 || department >= DEPT_COUNT) {
        return "Unknown";
    }
    return DEPT_LABELS[department];
}

const char *department_token(Department department) {
    if (department < 0 || department >= DEPT_COUNT) {
        return "unknown";
    }
    return DEPT_TOKENS[department];
}

const char *semester_name(Semester semester) {
    if (semester < 0 || semester >= SEMESTER_COUNT) {
        return "Unknown";
    }
    return SEMESTER_LABELS[semester];
}

const char *semester_token(Semester semester) {
    if (semester < 0 || semester >= SEMESTER_COUNT) {
        return "unknown";
    }
    return SEMESTER_TOKENS[semester];
}

const char *sort_field_name(SortField field) {
    if (field < 0 || field >= SORT_FIELD_COUNT) {
        return "unknown";
    }
    return SORT_LABELS[field];
}

const char *course_status_message(CourseStatus status) {
    switch (status) {
        case COURSE_OK: return "OK";
        case COURSE_ERR_MEMORY: return "Out of memory.";
        case COURSE_ERR_NOT_FOUND: return "No course with that ID exists.";
        case COURSE_ERR_DUPLICATE: return "That ID or course code is already in use.";
        case COURSE_ERR_INVALID: return "The course is not valid.";
        default: return "Unknown error.";
    }
}

int parse_department(const char *text, Department *out) {
    char buf[64];
    int number;
    if (text == NULL || out == NULL) {
        return 0;
    }
    str_copy_trunc(buf, sizeof buf, text);
    str_trim(buf);
    if (parse_strict_int(buf, &number)) {
        if (number >= 1 && number <= (int)DEPT_COUNT) {
            *out = (Department)(number - 1);
            return 1;
        }
        return 0;
    }
    normalize_key(buf);
    if (strcmp(buf, "cs") == 0 || strcmp(buf, "computer_science") == 0 ||
        strcmp(buf, "computerscience") == 0) {
        *out = DEPT_COMPUTER_SCIENCE;
        return 1;
    }
    if (strcmp(buf, "math") == 0 || strcmp(buf, "mathematics") == 0) {
        *out = DEPT_MATHEMATICS;
        return 1;
    }
    if (strcmp(buf, "phys") == 0 || strcmp(buf, "physics") == 0) {
        *out = DEPT_PHYSICS;
        return 1;
    }
    if (strcmp(buf, "bus") == 0 || strcmp(buf, "business") == 0) {
        *out = DEPT_BUSINESS;
        return 1;
    }
    if (strcmp(buf, "eng") == 0 || strcmp(buf, "engineering") == 0) {
        *out = DEPT_ENGINEERING;
        return 1;
    }
    if (strcmp(buf, "lit") == 0 || strcmp(buf, "literature") == 0) {
        *out = DEPT_LITERATURE;
        return 1;
    }
    return 0;
}

int parse_semester(const char *text, Semester *out) {
    char buf[32];
    int number;
    if (text == NULL || out == NULL) {
        return 0;
    }
    str_copy_trunc(buf, sizeof buf, text);
    str_trim(buf);
    if (parse_strict_int(buf, &number)) {
        if (number >= 1 && number <= (int)SEMESTER_COUNT) {
            *out = (Semester)(number - 1);
            return 1;
        }
        return 0;
    }
    normalize_key(buf);
    if (strcmp(buf, "fall") == 0 || strcmp(buf, "autumn") == 0) {
        *out = SEMESTER_FALL;
        return 1;
    }
    if (strcmp(buf, "spring") == 0) {
        *out = SEMESTER_SPRING;
        return 1;
    }
    if (strcmp(buf, "summer") == 0) {
        *out = SEMESTER_SUMMER;
        return 1;
    }
    return 0;
}

int parse_sort_field(const char *text, SortField *out) {
    char buf[32];
    SortField field;
    if (text == NULL || out == NULL) {
        return 0;
    }
    str_copy_trunc(buf, sizeof buf, text);
    str_trim(buf);
    normalize_key(buf);
    if (strcmp(buf, "firstname") == 0 || strcmp(buf, "first_name") == 0) {
        *out = SORT_FIRST_NAME;
        return 1;
    }
    if (strcmp(buf, "lastname") == 0 || strcmp(buf, "last_name") == 0 ||
        strcmp(buf, "instructor") == 0) {
        *out = SORT_LAST_NAME;
        return 1;
    }
    if (strcmp(buf, "dept") == 0) {
        *out = SORT_DEPARTMENT;
        return 1;
    }
    if (strcmp(buf, "credit") == 0) {
        *out = SORT_CREDITS;
        return 1;
    }
    if (strcmp(buf, "sem") == 0) {
        *out = SORT_SEMESTER;
        return 1;
    }
    for (field = SORT_ID; field < SORT_FIELD_COUNT; field++) {
        if (strcmp(buf, SORT_LABELS[field]) == 0) {
            *out = field;
            return 1;
        }
    }
    return 0;
}

int course_code_is_valid(const char *text) {
    size_t length;
    size_t i;
    int alnum_count = 0;
    if (text == NULL) {
        return 0;
    }
    length = strlen(text);
    if (length < 2 || length >= COURSE_CODE_LEN) {
        return 0;
    }
    for (i = 0; i < length; i++) {
        unsigned char ch = (unsigned char)text[i];
        if (isalnum(ch)) {
            alnum_count++;
        } else if (ch != '-') {
            return 0;
        }
    }
    return alnum_count > 0;
}

int course_person_name_is_valid(const char *text) {
    int letters = 0;
    if (text == NULL || is_blank(text) || has_forbidden_char(text)) {
        return 0;
    }
    if (strlen(text) >= PERSON_NAME_LEN) {
        return 0;
    }
    while (*text != '\0') {
        unsigned char ch = (unsigned char)*text;
        if (isalpha(ch)) {
            letters++;
        } else if (ch != ' ' && ch != '-' && ch != '\'' && ch != '.') {
            return 0;
        }
        text++;
    }
    return letters > 0;
}

int course_label_is_valid(const char *text) {
    if (text == NULL || is_blank(text) || has_forbidden_char(text)) {
        return 0;
    }
    return 1;
}

void course_normalize(Course *course) {
    if (course == NULL) {
        return;
    }
    str_trim(course->code);
    str_upper(course->code);
    str_trim(course->title);
    str_trim(course->instructor.first);
    str_trim(course->instructor.last);
    str_trim(course->location.building);
    str_trim(course->location.room);
}

CourseStatus course_validate(const Course *course, char *error, size_t error_len) {
    if (course == NULL) {
        set_error(error, error_len, "Missing course.");
        return COURSE_ERR_INVALID;
    }
    if (course->id <= 0) {
        set_error(error, error_len, "Course ID must be a positive whole number.");
        return COURSE_ERR_INVALID;
    }
    if (!course_code_is_valid(course->code)) {
        set_error(error, error_len,
                  "Course code must be 2 to 15 letters, digits, or hyphens.");
        return COURSE_ERR_INVALID;
    }
    if (!course_label_is_valid(course->title) || strlen(course->title) >= COURSE_TITLE_LEN) {
        set_error(error, error_len, "Title is required and cannot contain '|'.");
        return COURSE_ERR_INVALID;
    }
    if (!course_person_name_is_valid(course->instructor.first)) {
        set_error(error, error_len, "Instructor first name must contain letters only.");
        return COURSE_ERR_INVALID;
    }
    if (!course_person_name_is_valid(course->instructor.last)) {
        set_error(error, error_len, "Instructor last name must contain letters only.");
        return COURSE_ERR_INVALID;
    }
    if (course->department < 0 || course->department >= DEPT_COUNT) {
        set_error(error, error_len, "Choose a valid department.");
        return COURSE_ERR_INVALID;
    }
    if (course->credits < 1 || course->credits > 6) {
        set_error(error, error_len, "Credits must be a whole number from 1 to 6.");
        return COURSE_ERR_INVALID;
    }
    if (course->rating != course->rating || course->rating < 0.0f || course->rating > 5.0f) {
        set_error(error, error_len, "Rating must be a number from 0.0 to 5.0.");
        return COURSE_ERR_INVALID;
    }
    if (course->capacity < 1 || course->capacity > 1000) {
        set_error(error, error_len, "Capacity must be a whole number from 1 to 1000.");
        return COURSE_ERR_INVALID;
    }
    if (course->enrolled < 0 || course->enrolled > course->capacity) {
        set_error(error, error_len,
                  "Enrolled students cannot be negative or greater than the capacity.");
        return COURSE_ERR_INVALID;
    }
    if (course->semester < 0 || course->semester >= SEMESTER_COUNT) {
        set_error(error, error_len, "Choose a valid semester.");
        return COURSE_ERR_INVALID;
    }
    if (course->year < 1990 || course->year > 2100) {
        set_error(error, error_len, "Year must be between 1990 and 2100.");
        return COURSE_ERR_INVALID;
    }
    if (!course_label_is_valid(course->location.building) ||
        strlen(course->location.building) >= BUILDING_LEN) {
        set_error(error, error_len, "Building is required and cannot contain '|'.");
        return COURSE_ERR_INVALID;
    }
    if (!course_label_is_valid(course->location.room) ||
        strlen(course->location.room) >= ROOM_LEN) {
        set_error(error, error_len, "Room is required and cannot contain '|'.");
        return COURSE_ERR_INVALID;
    }
    set_error(error, error_len, "");
    return COURSE_OK;
}

void catalog_init(Catalog *catalog) {
    catalog->items = NULL;
    catalog->count = 0;
    catalog->capacity = 0;
}

void catalog_free(Catalog *catalog) {
    if (catalog == NULL) {
        return;
    }
    free(catalog->items);
    catalog->items = NULL;
    catalog->count = 0;
    catalog->capacity = 0;
}

size_t catalog_count(const Catalog *catalog) {
    if (catalog == NULL) {
        return 0;
    }
    return catalog->count;
}

int catalog_next_id(const Catalog *catalog) {
    int max_id = 0;
    const Course *course;
    const Course *end;
    if (catalog == NULL || catalog->items == NULL) {
        return 1;
    }
    end = catalog->items + catalog->count;
    for (course = catalog->items; course < end; course++) {
        if (course->id > max_id) {
            max_id = course->id;
        }
    }
    return max_id + 1;
}

static int grow_catalog(Catalog *catalog) {
    size_t new_capacity = (catalog->capacity == 0) ? 8 : catalog->capacity * 2;
    Course *grown = realloc(catalog->items, new_capacity * sizeof(*grown));
    if (grown == NULL) {
        return 0;
    }
    catalog->items = grown;
    catalog->capacity = new_capacity;
    return 1;
}

Course *catalog_find_by_id(Catalog *catalog, int id) {
    Course *course;
    Course *end;
    if (catalog == NULL || catalog->items == NULL) {
        return NULL;
    }
    end = catalog->items + catalog->count;
    for (course = catalog->items; course < end; course++) {
        if (course->id == id) {
            return course;
        }
    }
    return NULL;
}

int catalog_code_exists(const Catalog *catalog, const char *code, int except_id) {
    const Course *course;
    const Course *end;
    if (catalog == NULL || catalog->items == NULL || code == NULL) {
        return 0;
    }
    end = catalog->items + catalog->count;
    for (course = catalog->items; course < end; course++) {
        if (course->id == except_id) {
            continue;
        }
        if (str_equal_ci(course->code, code)) {
            return 1;
        }
    }
    return 0;
}

CourseStatus catalog_add(Catalog *catalog, Course *course) {
    char error[160];
    if (catalog == NULL || course == NULL) {
        return COURSE_ERR_INVALID;
    }
    course_normalize(course);
    if (course_validate(course, error, sizeof error) != COURSE_OK) {
        return COURSE_ERR_INVALID;
    }
    if (catalog_find_by_id(catalog, course->id) != NULL ||
        catalog_code_exists(catalog, course->code, -1)) {
        return COURSE_ERR_DUPLICATE;
    }
    if (catalog->count == catalog->capacity && !grow_catalog(catalog)) {
        return COURSE_ERR_MEMORY;
    }
    catalog->items[catalog->count] = *course;
    catalog->count++;
    return COURSE_OK;
}

CourseStatus catalog_update(Catalog *catalog, Course *course) {
    Course *slot;
    char error[160];
    if (catalog == NULL || course == NULL) {
        return COURSE_ERR_INVALID;
    }
    course_normalize(course);
    if (course_validate(course, error, sizeof error) != COURSE_OK) {
        return COURSE_ERR_INVALID;
    }
    slot = catalog_find_by_id(catalog, course->id);
    if (slot == NULL) {
        return COURSE_ERR_NOT_FOUND;
    }
    if (catalog_code_exists(catalog, course->code, course->id)) {
        return COURSE_ERR_DUPLICATE;
    }
    *slot = *course;
    return COURSE_OK;
}

CourseStatus catalog_remove_by_id(Catalog *catalog, int id) {
    size_t index;
    if (catalog == NULL) {
        return COURSE_ERR_INVALID;
    }
    for (index = 0; index < catalog->count; index++) {
        if (catalog->items[index].id == id) {
            size_t tail = catalog->count - index - 1;
            if (tail > 0) {
                memmove(&catalog->items[index],
                        &catalog->items[index + 1],
                        tail * sizeof(Course));
            }
            catalog->count--;
            return COURSE_OK;
        }
    }
    return COURSE_ERR_NOT_FOUND;
}

void filter_init(CourseFilter *filter) {
    if (filter != NULL) {
        memset(filter, 0, sizeof(*filter));
    }
}

int filter_is_empty(const CourseFilter *filter) {
    if (filter == NULL) {
        return 1;
    }
    return !(filter->has_id || filter->has_code || filter->has_title ||
             filter->has_first || filter->has_last || filter->has_department ||
             filter->has_credits || filter->has_rating || filter->has_capacity ||
             filter->has_enrolled || filter->has_semester || filter->has_year ||
             filter->has_building || filter->has_room);
}

int course_matches(const Course *course, const CourseFilter *filter) {
    if (course == NULL || filter == NULL) {
        return 0;
    }
    if (filter->has_id && !match_int(course->id, filter->id_op, filter->id)) {
        return 0;
    }
    if (filter->has_code && !str_contains_ci(course->code, filter->code)) {
        return 0;
    }
    if (filter->has_title && !str_contains_ci(course->title, filter->title)) {
        return 0;
    }
    if (filter->has_first && !str_contains_ci(course->instructor.first, filter->first)) {
        return 0;
    }
    if (filter->has_last && !str_contains_ci(course->instructor.last, filter->last)) {
        return 0;
    }
    if (filter->has_department && course->department != filter->department) {
        return 0;
    }
    if (filter->has_credits && !match_int(course->credits, filter->credits_op, filter->credits)) {
        return 0;
    }
    if (filter->has_rating && !match_float(course->rating, filter->rating_op, filter->rating)) {
        return 0;
    }
    if (filter->has_capacity &&
        !match_int(course->capacity, filter->capacity_op, filter->capacity)) {
        return 0;
    }
    if (filter->has_enrolled &&
        !match_int(course->enrolled, filter->enrolled_op, filter->enrolled)) {
        return 0;
    }
    if (filter->has_semester && course->semester != filter->semester) {
        return 0;
    }
    if (filter->has_year && !match_int(course->year, filter->year_op, filter->year)) {
        return 0;
    }
    if (filter->has_building &&
        !str_contains_ci(course->location.building, filter->building)) {
        return 0;
    }
    if (filter->has_room && !str_contains_ci(course->location.room, filter->room)) {
        return 0;
    }
    return 1;
}

CourseStatus catalog_search(const Catalog *catalog, const CourseFilter *filter,
                            size_t **out_indices, size_t *out_count) {
    size_t *indices;
    size_t found = 0;
    size_t room = 8;
    size_t index;
    if (out_indices == NULL || out_count == NULL) {
        return COURSE_ERR_INVALID;
    }
    *out_indices = NULL;
    *out_count = 0;
    if (catalog == NULL || filter == NULL) {
        return COURSE_ERR_INVALID;
    }
    if (catalog->count == 0) {
        return COURSE_OK;
    }
    indices = malloc(room * sizeof(*indices));
    if (indices == NULL) {
        return COURSE_ERR_MEMORY;
    }
    for (index = 0; index < catalog->count; index++) {
        if (!course_matches(&catalog->items[index], filter)) {
            continue;
        }
        if (found == room) {
            size_t new_room = room * 2;
            size_t *grown = realloc(indices, new_room * sizeof(*indices));
            if (grown == NULL) {
                free(indices);
                return COURSE_ERR_MEMORY;
            }
            indices = grown;
            room = new_room;
        }
        indices[found++] = index;
    }
    if (found == 0) {
        free(indices);
        return COURSE_OK;
    }
    *out_indices = indices;
    *out_count = found;
    return COURSE_OK;
}

static int compare_courses(const void *left, const void *right) {
    const Course *a = left;
    const Course *b = right;
    int cmp = 0;
    switch (g_sort_field) {
        case SORT_ID:
            cmp = cmp_int(a->id, b->id);
            break;
        case SORT_CODE:
            cmp = cmp_str(a->code, b->code);
            break;
        case SORT_TITLE:
            cmp = cmp_str(a->title, b->title);
            break;
        case SORT_FIRST_NAME:
            cmp = cmp_str(a->instructor.first, b->instructor.first);
            break;
        case SORT_LAST_NAME:
            cmp = cmp_str(a->instructor.last, b->instructor.last);
            break;
        case SORT_DEPARTMENT:
            cmp = cmp_str(department_name(a->department), department_name(b->department));
            break;
        case SORT_CREDITS:
            cmp = cmp_int(a->credits, b->credits);
            break;
        case SORT_RATING:
            cmp = cmp_float(a->rating, b->rating);
            break;
        case SORT_CAPACITY:
            cmp = cmp_int(a->capacity, b->capacity);
            break;
        case SORT_ENROLLED:
            cmp = cmp_int(a->enrolled, b->enrolled);
            break;
        case SORT_SEMESTER:
            cmp = cmp_str(semester_name(a->semester), semester_name(b->semester));
            break;
        case SORT_YEAR:
            cmp = cmp_int(a->year, b->year);
            break;
        case SORT_BUILDING:
            cmp = cmp_str(a->location.building, b->location.building);
            break;
        case SORT_ROOM:
            cmp = cmp_str(a->location.room, b->location.room);
            break;
        default:
            cmp = 0;
            break;
    }
    if (cmp == 0) {
        return cmp_int(a->id, b->id);
    }
    return g_sort_descending ? -cmp : cmp;
}

void catalog_sort(Catalog *catalog, SortField field, int descending) {
    if (catalog == NULL || catalog->count < 2 || catalog->items == NULL) {
        return;
    }
    g_sort_field = field;
    g_sort_descending = descending ? 1 : 0;
    qsort(catalog->items, catalog->count, sizeof(Course), compare_courses);
}

CourseStatus catalog_clone(const Catalog *source, Catalog *dest) {
    if (source == NULL || dest == NULL) {
        return COURSE_ERR_INVALID;
    }
    catalog_init(dest);
    if (source->count == 0) {
        return COURSE_OK;
    }
    dest->items = malloc(source->count * sizeof(Course));
    if (dest->items == NULL) {
        return COURSE_ERR_MEMORY;
    }
    memcpy(dest->items, source->items, source->count * sizeof(Course));
    dest->count = source->count;
    dest->capacity = source->count;
    return COURSE_OK;
}
