
#ifndef COURSE_H
#define COURSE_H

#include <stddef.h>

#define COURSE_CODE_LEN 16
#define COURSE_TITLE_LEN 80
#define PERSON_NAME_LEN 40
#define BUILDING_LEN 40
#define ROOM_LEN 16

typedef enum {
    DEPT_COMPUTER_SCIENCE = 0,
    DEPT_MATHEMATICS,
    DEPT_PHYSICS,
    DEPT_BUSINESS,
    DEPT_ENGINEERING,
    DEPT_LITERATURE,
    DEPT_COUNT
} Department;

typedef enum {
    SEMESTER_FALL = 0,
    SEMESTER_SPRING,
    SEMESTER_SUMMER,
    SEMESTER_COUNT
} Semester;

typedef enum {
    CMP_EQ = 0,
    CMP_GT,
    CMP_LT,
    CMP_GE,
    CMP_LE
} CompareOp;

typedef enum {
    SORT_ID = 0,
    SORT_CODE,
    SORT_TITLE,
    SORT_FIRST_NAME,
    SORT_LAST_NAME,
    SORT_DEPARTMENT,
    SORT_CREDITS,
    SORT_RATING,
    SORT_CAPACITY,
    SORT_ENROLLED,
    SORT_SEMESTER,
    SORT_YEAR,
    SORT_BUILDING,
    SORT_ROOM,
    SORT_FIELD_COUNT
} SortField;

typedef enum {
    COURSE_OK = 0,
    COURSE_ERR_MEMORY,
    COURSE_ERR_NOT_FOUND,
    COURSE_ERR_DUPLICATE,
    COURSE_ERR_INVALID
} CourseStatus;

typedef struct {
    char first[PERSON_NAME_LEN];
    char last[PERSON_NAME_LEN];
} PersonName;

typedef struct {
    char building[BUILDING_LEN];
    char room[ROOM_LEN];
} Classroom;

/*
 * Attributes:
 *  1. id           unique positive integer
 *  2. code         for example CS101
 *  3. title
 *  4. instructor   PersonName (first, last)
 *  5. department
 *  6. credits
 *  7. rating       0.0 to 5.0
 *  8. capacity
 *  9. enrolled
 * 10. semester
 * 11. year
 * 12. location     Classroom (building, room)
 */
typedef struct {
    int id;
    char code[COURSE_CODE_LEN];
    char title[COURSE_TITLE_LEN];
    PersonName instructor;
    Department department;
    int credits;
    float rating;
    int capacity;
    int enrolled;
    Semester semester;
    int year;
    Classroom location;
} Course;

typedef struct {
    Course *items;
    size_t count;
    size_t capacity;
} Catalog;


typedef struct {
    int has_id;
    CompareOp id_op;
    int id;

    int has_code;
    char code[COURSE_CODE_LEN];

    int has_title;
    char title[COURSE_TITLE_LEN];

    int has_first;
    char first[PERSON_NAME_LEN];

    int has_last;
    char last[PERSON_NAME_LEN];

    int has_department;
    Department department;

    int has_credits;
    CompareOp credits_op;
    int credits;

    int has_rating;
    CompareOp rating_op;
    float rating;

    int has_capacity;
    CompareOp capacity_op;
    int capacity;

    int has_enrolled;
    CompareOp enrolled_op;
    int enrolled;

    int has_semester;
    Semester semester;

    int has_year;
    CompareOp year_op;
    int year;

    int has_building;
    char building[BUILDING_LEN];

    int has_room;
    char room[ROOM_LEN];
} CourseFilter;

void catalog_init(Catalog *catalog);
void catalog_free(Catalog *catalog);
size_t catalog_count(const Catalog *catalog);
int catalog_next_id(const Catalog *catalog);

void course_normalize(Course *course);

CourseStatus course_validate(const Course *course, char *error, size_t error_len);
int course_code_is_valid(const char *text);
int course_person_name_is_valid(const char *text);
int course_label_is_valid(const char *text);

CourseStatus catalog_add(Catalog *catalog, Course *course);
CourseStatus catalog_update(Catalog *catalog, Course *course);
CourseStatus catalog_remove_by_id(Catalog *catalog, int id);

Course *catalog_find_by_id(Catalog *catalog, int id);
int catalog_code_exists(const Catalog *catalog, const char *code, int except_id);

void filter_init(CourseFilter *filter);
int filter_is_empty(const CourseFilter *filter);
int course_matches(const Course *course, const CourseFilter *filter);

CourseStatus catalog_search(const Catalog *catalog, const CourseFilter *filter,
                            size_t **out_indices, size_t *out_count);

void catalog_sort(Catalog *catalog, SortField field, int descending);
CourseStatus catalog_clone(const Catalog *source, Catalog *dest);

const char *department_name(Department department);
const char *department_token(Department department);
const char *semester_name(Semester semester);
const char *semester_token(Semester semester);
const char *sort_field_name(SortField field);
const char *course_status_message(CourseStatus status);

int parse_department(const char *text, Department *out);
int parse_semester(const char *text, Semester *out);
int parse_sort_field(const char *text, SortField *out);
int parse_compare_op(const char *text, CompareOp *out);
int parse_strict_int(const char *text, int *out);
int parse_strict_float(const char *text, float *out);
int parse_number_constraint_int(const char *text, CompareOp *op, int *out);
int parse_number_constraint_float(const char *text, CompareOp *op, float *out);

int str_equal_ci(const char *left, const char *right);
int str_contains_ci(const char *haystack, const char *needle);
void str_copy_trunc(char *dest, size_t dest_len, const char *src);
void str_trim(char *text);

#endif
