
#include "cli.h"

#include "storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_DATA_FILE "data/courses.txt"

enum {
    FIELD_CODE = 0,
    FIELD_TITLE,
    FIELD_FIRST,
    FIELD_LAST,
    FIELD_DEPARTMENT,
    FIELD_CREDITS,
    FIELD_RATING,
    FIELD_CAPACITY,
    FIELD_ENROLLED,
    FIELD_SEMESTER,
    FIELD_YEAR,
    FIELD_BUILDING,
    FIELD_ROOM
};

_Static_assert(FIELD_ROOM + 1 == COURSE_FIELD_COUNT, "Course field count is out of date.");

static const char *const FIELD_FLAG_NAMES[COURSE_FIELD_COUNT] = {
    "--code", "--title", "--first", "--last", "--department",
    "--credits", "--rating", "--capacity", "--enrolled",
    "--semester", "--year", "--building", "--room"
};

static const char *const SORT_MENU_LABELS[SORT_FIELD_COUNT] = {
    "ID",
    "Code",
    "Title",
    "Instructor first name",
    "Instructor last name",
    "Department",
    "Credits",
    "Rating",
    "Capacity",
    "Enrolled",
    "Semester",
    "Year",
    "Building",
    "Room"
};

static int command_is(const ProgramOptions *options, const char *name) {
    return options->command != NULL && str_equal_ci(options->command, name);
}

static int read_line(const char *prompt, char *buf, size_t buf_len) {
    int ch;
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, (int)buf_len, stdin) == NULL) {
        return 0;
    }
    if (strchr(buf, '\n') == NULL) {
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
        return -1;
    }
    str_trim(buf);
    return 1;
}

static int user_said_yes(const char *prompt) {
    char buf[32];
    int rc = read_line(prompt, buf, sizeof buf);
    if (rc != 1) {
        return 0;
    }
    return str_equal_ci(buf, "y") || str_equal_ci(buf, "yes");
}


static int prompt_optional(const char *prompt, char *buf, size_t buf_len) {
    for (;;) {
        int rc = read_line(prompt, buf, buf_len);
        if (rc == 0) {
            return -1;
        }
        if (rc < 0) {
            printf("That line is too long.\n");
            continue;
        }
        if (str_equal_ci(buf, "cancel")) {
            return -1;
        }
        if (buf[0] == '\0') {
            return 0;
        }
        return 1;
    }
}

static int prompt_text(const char *prompt, char *dest, size_t dest_len,
                       int (*valid)(const char *), const char *message) {
    char buf[320];
    for (;;) {
        int rc = read_line(prompt, buf, sizeof buf);
        if (rc == 0) {
            return 0;
        }
        if (rc < 0) {
            printf("That line is too long.\n");
            continue;
        }
        if (str_equal_ci(buf, "cancel")) {
            return 0;
        }
        if (buf[0] == '\0') {
            printf("This value is required.\n");
            continue;
        }
        if (strlen(buf) >= dest_len || strchr(buf, '|') != NULL) {
            printf("Use at most %u characters, and do not type '|'.\n",
                   (unsigned)(dest_len - 1));
            continue;
        }
        if (valid != NULL && !valid(buf)) {
            printf("%s\n", message);
            continue;
        }
        str_copy_trunc(dest, dest_len, buf);
        return 1;
    }
}

static int prompt_int_range(const char *prompt, int min_value, int max_value, int *out) {
    char buf[64];
    for (;;) {
        int rc = read_line(prompt, buf, sizeof buf);
        int value;
        if (rc == 0) {
            return 0;
        }
        if (rc < 0) {
            printf("That line is too long.\n");
            continue;
        }
        if (str_equal_ci(buf, "cancel")) {
            return 0;
        }
        if (!parse_strict_int(buf, &value)) {
            printf("Enter a whole number. Letters are not allowed.\n");
            continue;
        }
        if (value < min_value || value > max_value) {
            printf("Enter a whole number from %d to %d.\n", min_value, max_value);
            continue;
        }
        *out = value;
        return 1;
    }
}

static int prompt_positive_id(const char *prompt, int *out) {
    char buf[64];
    for (;;) {
        int rc = read_line(prompt, buf, sizeof buf);
        int value;
        if (rc == 0) {
            return 0;
        }
        if (rc < 0) {
            printf("That line is too long.\n");
            continue;
        }
        if (str_equal_ci(buf, "cancel")) {
            return 0;
        }
        if (!parse_strict_int(buf, &value)) {
            printf("Enter a whole number. Letters are not allowed.\n");
            continue;
        }
        if (value <= 0) {
            printf("Course ID must be a positive whole number.\n");
            continue;
        }
        *out = value;
        return 1;
    }
}

static int prompt_rating(const char *prompt, float *out) {
    char buf[64];
    for (;;) {
        int rc = read_line(prompt, buf, sizeof buf);
        float value;
        if (rc == 0) {
            return 0;
        }
        if (rc < 0) {
            printf("That line is too long.\n");
            continue;
        }
        if (str_equal_ci(buf, "cancel")) {
            return 0;
        }
        if (!parse_strict_float(buf, &value)) {
            printf("Enter a number such as 4.5. Letters are not allowed.\n");
            continue;
        }
        if (value < 0.0f || value > 5.0f) {
            printf("Rating must be from 0.0 to 5.0.\n");
            continue;
        }
        *out = value;
        return 1;
    }
}

static void print_department_choices(void) {
    Department department;
    printf("Departments:\n");
    for (department = DEPT_COMPUTER_SCIENCE; department < DEPT_COUNT; department++) {
        printf("  %d. %s\n", (int)department + 1, department_name(department));
    }
}

static void print_semester_choices(void) {
    Semester semester;
    printf("Semesters:\n");
    for (semester = SEMESTER_FALL; semester < SEMESTER_COUNT; semester++) {
        printf("  %d. %s\n", (int)semester + 1, semester_name(semester));
    }
}

static int prompt_department(Department *out) {
    char buf[64];
    print_department_choices();
    for (;;) {
        int rc = read_line("Department: ", buf, sizeof buf);
        if (rc == 0) {
            return 0;
        }
        if (rc < 0) {
            printf("That line is too long.\n");
            continue;
        }
        if (str_equal_ci(buf, "cancel")) {
            return 0;
        }
        if (!parse_department(buf, out)) {
            printf("Unknown department. Type the number or the name.\n");
            continue;
        }
        return 1;
    }
}

static int prompt_semester(Semester *out) {
    char buf[64];
    print_semester_choices();
    for (;;) {
        int rc = read_line("Semester: ", buf, sizeof buf);
        if (rc == 0) {
            return 0;
        }
        if (rc < 0) {
            printf("That line is too long.\n");
            continue;
        }
        if (str_equal_ci(buf, "cancel")) {
            return 0;
        }
        if (!parse_semester(buf, out)) {
            printf("Unknown semester. Type 1 (Fall), 2 (Spring), or 3 (Summer).\n");
            continue;
        }
        return 1;
    }
}

static void print_table_header(void) {
    printf("%-4s %-8s %-28s %-20s %-16s %2s %6s %7s %-12s %-16s %-6s\n",
           "ID", "Code", "Title", "Instructor", "Department", "Cr", "Rating",
           "Enr/Cap", "Term", "Building", "Room");
    printf("---- -------- ---------------------------- -------------------- "
           "---------------- -- ------ ------- ------------ ---------------- ------\n");
}

static void print_course_row(const Course *course) {
    char instructor[PERSON_NAME_LEN * 2];
    char seats[16];
    char term[24];
    snprintf(instructor, sizeof instructor, "%s %s",
             course->instructor.first, course->instructor.last);
    snprintf(seats, sizeof seats, "%d/%d", course->enrolled, course->capacity);
    snprintf(term, sizeof term, "%s %d", semester_name(course->semester), course->year);
    printf("%-4d %-8s %-28.28s %-20.20s %-16.16s %2d %6.2f %-7s %-12s %-16.16s %-6.6s\n",
           course->id,
           course->code,
           course->title,
           instructor,
           department_name(course->department),
           course->credits,
           course->rating,
           seats,
           term,
           course->location.building,
           course->location.room);
}

static void print_course_detail(const Course *course) {
    printf("\nID:          %d\n", course->id);
    printf("Code:        %s\n", course->code);
    printf("Title:       %s\n", course->title);
    printf("Instructor:  %s %s\n", course->instructor.first, course->instructor.last);
    printf("Department:  %s\n", department_name(course->department));
    printf("Credits:     %d\n", course->credits);
    printf("Rating:      %.2f\n", course->rating);
    printf("Capacity:    %d\n", course->capacity);
    printf("Enrolled:    %d\n", course->enrolled);
    printf("Semester:    %s\n", semester_name(course->semester));
    printf("Year:        %d\n", course->year);
    printf("Building:    %s\n", course->location.building);
    printf("Room:        %s\n", course->location.room);
    printf("\n");
}

static void print_catalog(const Catalog *catalog) {
    size_t index;
    if (catalog->count == 0) {
        printf("There are no courses stored yet.\n");
        return;
    }
    print_table_header();
    for (index = 0; index < catalog->count; index++) {
        print_course_row(&catalog->items[index]);
    }
    printf("%lu total courses.\n", (unsigned long)catalog->count);
}

static void print_matches(const Catalog *catalog, const size_t *indices, size_t count) {
    size_t index;
    if (count == 0) {
        printf("No courses matched.\n");
        return;
    }
    print_table_header();
    for (index = 0; index < count; index++) {
        print_course_row(&catalog->items[indices[index]]);
    }
    printf("%lu course(s) matched.\n", (unsigned long)count);
}

static int persist_catalog(const Catalog *catalog, const char *path, int *dirty) {
    char error[256];
    if (storage_save(catalog, path, error, sizeof error) != 0) {
        fprintf(stderr, "Save failed: %s\n", error);
        if (dirty != NULL) {
            *dirty = 1;
        }
        return -1;
    }
    printf("Saved %lu total courses to %s\n",
           (unsigned long)catalog_count(catalog), path);
    if (dirty != NULL) {
        *dirty = 0;
    }
    return 0;
}

static int commit_course(Catalog *catalog, Course *course) {
    char error[200];
    CourseStatus status;
    course_normalize(course);
    if (course_validate(course, error, sizeof error) != COURSE_OK) {
        printf("%s\n", error);
        return 0;
    }
    if (catalog_code_exists(catalog, course->code, course->id)) {
        printf("A course with the code %s already exists.\n", course->code);
        return 0;
    }
    if (catalog_find_by_id(catalog, course->id) == NULL) {
        status = catalog_add(catalog, course);
    } else {
        status = catalog_update(catalog, course);
    }
    if (status != COURSE_OK) {
        printf("%s\n", course_status_message(status));
        return 0;
    }
    return 1;
}

static int create_course_interactive(Catalog *catalog, const char *path, int *dirty) {
    Course course;
    printf("\nCreate a course. Type cancel to stop.\n");
    memset(&course, 0, sizeof course);
    if (!prompt_text("Course code (example CS101): ", course.code, sizeof course.code,
                     course_code_is_valid,
                     "Use 2 to 15 letters, digits, or hyphens.")) {
        printf("Create cancelled.\n");
        return 0;
    }
    if (!prompt_text("Title: ", course.title, sizeof course.title, course_label_is_valid,
                     "Title cannot be blank.")) {
        printf("Create cancelled.\n");
        return 0;
    }
    if (!prompt_text("Instructor first name: ", course.instructor.first,
                     sizeof course.instructor.first, course_person_name_is_valid,
                     "Use letters, spaces, hyphens, or apostrophes.")) {
        printf("Create cancelled.\n");
        return 0;
    }
    if (!prompt_text("Instructor last name: ", course.instructor.last,
                    sizeof course.instructor.last, course_person_name_is_valid,
                    "Use letters, spaces, hyphens, or apostrophes.")) {
        printf("Create cancelled.\n");
        return 0;
    }
    if (!prompt_department(&course.department) ||
        !prompt_int_range("Credits (1-6): ", 1, 6, &course.credits) ||
        !prompt_rating("Rating (0.0 to 5.0): ", &course.rating) ||
        !prompt_int_range("Capacity (1-1000): ", 1, 1000, &course.capacity) ||
        !prompt_int_range("Enrolled students: ", 0, course.capacity, &course.enrolled) ||
        !prompt_semester(&course.semester) ||
        !prompt_int_range("Year (1990-2100): ", 1990, 2100, &course.year) ||
        !prompt_text("Building: ", course.location.building, sizeof course.location.building,
                     course_label_is_valid, "Building cannot be blank.") ||
        !prompt_text("Room: ", course.location.room, sizeof course.location.room,
                     course_label_is_valid, "Room cannot be blank.")) {
        printf("Create cancelled.\n");
        return 0;
    }

    course.id = catalog_next_id(catalog);
    if (!commit_course(catalog, &course)) {
        return 0;
    }
    print_course_detail(&course);
    printf("Created course %d.\n", course.id);
    persist_catalog(catalog, path, dirty);
    return 1;
}

static int restore_course(Catalog *catalog, int id, Course *edited) {
    Course *slot = catalog_find_by_id(catalog, id);
    if (slot == NULL) {
        return 0;
    }
    *edited = *slot;
    return 1;
}

static int change_text_field(const char *prompt, char *dest, size_t dest_len,
                             int (*valid)(const char *), const char *message) {
    char buf[320];
    if (!prompt_text(prompt, buf, sizeof buf, valid, message)) {
        printf("Field was not changed.\n");
        return 0;
    }
    if (strlen(buf) >= dest_len) {
        printf("That is too long for this field.\n");
        return 0;
    }
    str_copy_trunc(dest, dest_len, buf);
    return 1;
}

static int edit_course_by_id(Catalog *catalog, int id, const char *path, int *dirty) {
    Course edited;
    int changed = 0;
    if (!restore_course(catalog, id, &edited)) {
        printf("No course with ID %d exists.\n", id);
        return 0;
    }

    for (;;) {
        int choice;
        int updated = 0;
        print_course_detail(&edited);
        printf("Change which field?\n");
        printf("  1. Code\n");
        printf("  2. Title\n");
        printf("  3. Instructor first name\n");
        printf("  4. Instructor last name\n");
        printf("  5. Department\n");
        printf("  6. Credits\n");
        printf("  7. Rating\n");
        printf("  8. Capacity\n");
        printf("  9. Enrolled\n");
        printf(" 10. Semester\n");
        printf(" 11. Year\n");
        printf(" 12. Building\n");
        printf(" 13. Room\n");
        printf("  0. Done\n");
        if (!prompt_int_range("Field: ", 0, 13, &choice)) {
            break;
        }
        if (choice == 0) {
            break;
        }

        switch (choice) {
            case 1:
                updated = change_text_field(
                    "New course code: ", edited.code, sizeof edited.code,
                    course_code_is_valid, "Use 2 to 15 letters, digits, or hyphens.");
                break;
            case 2:
                updated = change_text_field(
                    "New title: ", edited.title, sizeof edited.title,
                    course_label_is_valid, "Title cannot be blank.");
                break;
            case 3:
                updated = change_text_field(
                    "New first name: ", edited.instructor.first,
                    sizeof edited.instructor.first, course_person_name_is_valid,
                    "Use letters, spaces, hyphens, or apostrophes.");
                break;
            case 4:
                updated = change_text_field(
                    "New last name: ", edited.instructor.last,
                    sizeof edited.instructor.last, course_person_name_is_valid,
                    "Use letters, spaces, hyphens, or apostrophes.");
                break;
            case 5:
                updated = prompt_department(&edited.department);
                break;
            case 6:
                updated = prompt_int_range("New credits (1-6): ", 1, 6, &edited.credits);
                break;
            case 7:
                updated = prompt_rating("New rating (0.0 to 5.0): ", &edited.rating);
                break;
            case 8:
                updated = prompt_int_range("New capacity (1-1000): ", 1, 1000, &edited.capacity);
                break;
            case 9:
                updated = prompt_int_range("New enrolled count: ", 0, 1000, &edited.enrolled);
                break;
            case 10:
                updated = prompt_semester(&edited.semester);
                break;
            case 11:
                updated = prompt_int_range("New year (1990-2100): ", 1990, 2100, &edited.year);
                break;
            case 12:
                updated = change_text_field(
                    "New building: ", edited.location.building,
                    sizeof edited.location.building, course_label_is_valid,
                    "Building cannot be blank.");
                break;
            case 13:
                updated = change_text_field(
                    "New room: ", edited.location.room, sizeof edited.location.room,
                    course_label_is_valid, "Room cannot be blank.");
                break;
            default:
                break;
        }

        if (!updated) {
            restore_course(catalog, id, &edited);
            continue;
        }
        if (!commit_course(catalog, &edited)) {
            restore_course(catalog, id, &edited);
            continue;
        }
        changed = 1;
        persist_catalog(catalog, path, dirty);
        restore_course(catalog, id, &edited);
    }
    return changed;
}

static int delete_course_by_id(Catalog *catalog, int id, const char *path, int *dirty, int ask) {
    Course *course = catalog_find_by_id(catalog, id);
    CourseStatus status;
    if (course == NULL) {
        printf("No course with ID %d exists.\n", id);
        return 0;
    }
    print_course_detail(course);
    if (ask && !user_said_yes("Delete this course? Type yes to confirm: ")) {
        printf("Delete cancelled.\n");
        return 0;
    }
    status = catalog_remove_by_id(catalog, id);
    if (status != COURSE_OK) {
        printf("%s\n", course_status_message(status));
        return 0;
    }
    printf("Deleted course %d.\n", id);
    persist_catalog(catalog, path, dirty);
    return 1;
}

static int result_contains_id(const Catalog *catalog, const size_t *indices,
                              size_t count, int id) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (catalog->items[indices[index]].id == id) {
            return 1;
        }
    }
    return 0;
}

static int prompt_optional_text_filter(const char *prompt, char *dest, size_t dest_len, int *flag) {
    char buf[320];
    for (;;) {
        int rc = prompt_optional(prompt, buf, sizeof buf);
        if (rc < 0) {
            return -1;
        }
        if (rc == 0) {
            return 0;
        }
        if (strlen(buf) >= dest_len || strchr(buf, '|') != NULL) {
            printf("That value is too long or contains '|'. Try again, or press Enter to skip.\n");
            continue;
        }
        str_copy_trunc(dest, dest_len, buf);
        *flag = 1;
        return 1;
    }
}

static int prompt_optional_int_filter(const char *prompt, int *flag, CompareOp *op, int *value) {
    char buf[64];
    for (;;) {
        int rc = prompt_optional(prompt, buf, sizeof buf);
        if (rc < 0) {
            return -1;
        }
        if (rc == 0) {
            return 0;
        }
        if (!parse_number_constraint_int(buf, op, value)) {
            printf("Use a whole number, for example 4, >3, >=3, or ge 3.\n");
            continue;
        }
        *flag = 1;
        return 1;
    }
}

static int prompt_optional_float_filter(const char *prompt, int *flag, CompareOp *op, float *value) {
    char buf[64];
    for (;;) {
        int rc = prompt_optional(prompt, buf, sizeof buf);
        if (rc < 0) {
            return -1;
        }
        if (rc == 0) {
            return 0;
        }
        if (!parse_number_constraint_float(buf, op, value)) {
            printf("Use a number, for example 4.0, >3, or gt 3.5.\n");
            continue;
        }
        *flag = 1;
        return 1;
    }
}

static int prompt_optional_department(Department *out, int *flag) {
    char buf[64];
    print_department_choices();
    for (;;) {
        int rc = prompt_optional("Department (Enter to skip): ", buf, sizeof buf);
        if (rc < 0) {
            return -1;
        }
        if (rc == 0) {
            return 0;
        }
        if (!parse_department(buf, out)) {
            printf("Unknown department. Type the number or the name, or press Enter to skip.\n");
            continue;
        }
        *flag = 1;
        return 1;
    }
}

static int prompt_optional_semester(Semester *out, int *flag) {
    char buf[64];
    print_semester_choices();
    for (;;) {
        int rc = prompt_optional("Semester (Enter to skip): ", buf, sizeof buf);
        if (rc < 0) {
            return -1;
        }
        if (rc == 0) {
            return 0;
        }
        if (!parse_semester(buf, out)) {
            printf("Unknown semester. Type 1, 2, 3, or the name. Press Enter to skip.\n");
            continue;
        }
        *flag = 1;
        return 1;
    }
}

static void act_on_search_result(Catalog *catalog, const char *path, int *dirty,
                                 const size_t *indices, size_t count) {
    char buf[64];
    int id;
    int action;
    for (;;) {
        int rc = read_line("ID to edit or delete (Enter to go back): ", buf, sizeof buf);
        if (rc == 0 || (rc == 1 && buf[0] == '\0')) {
            return;
        }
        if (rc < 0 || !parse_strict_int(buf, &id) || id <= 0) {
            printf("Enter a course ID from the table, or press Enter to go back.\n");
            continue;
        }
        if (!result_contains_id(catalog, indices, count, id)) {
            printf("ID %d is not in these search results.\n", id);
            continue;
        }
        break;
    }

    {
        Course *selected = catalog_find_by_id(catalog, id);
        if (selected == NULL) {
            printf("No course with ID %d exists.\n", id);
            return;
        }
        print_course_detail(selected);
    }
    printf("  1. Edit this course\n");
    printf("  2. Delete this course\n");
    printf("  3. Back\n");
    if (!prompt_int_range("Action: ", 1, 3, &action)) {
        return;
    }
    if (action == 1) {
        edit_course_by_id(catalog, id, path, dirty);
    } else if (action == 2) {
        delete_course_by_id(catalog, id, path, dirty, 1);
    }
}

static void search_interactive(Catalog *catalog, const char *path, int *dirty) {
    CourseFilter filter;
    size_t *indices = NULL;
    size_t count = 0;
    CourseStatus status;
    int step;

    if (catalog_count(catalog) == 0) {
        printf("There are no courses stored yet.\n");
        return;
    }

    filter_init(&filter);
    printf("\nSearch. Press Enter to skip a field. You can fill any combination.\n");
    printf("Numbers can include an operator: 4, >3, >=3, <6, or ge 3.\n");
    printf("Type cancel to stop.\n\n");

    step = prompt_optional_int_filter("Course ID: ", &filter.has_id, &filter.id_op, &filter.id);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_text_filter("Code contains: ", filter.code, sizeof filter.code, &filter.has_code);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_text_filter("Title contains: ", filter.title, sizeof filter.title, &filter.has_title);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_text_filter("Instructor first name contains: ",
                                      filter.first, sizeof filter.first, &filter.has_first);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_text_filter("Instructor last name contains: ",
                                      filter.last, sizeof filter.last, &filter.has_last);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_department(&filter.department, &filter.has_department);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_int_filter("Credits: ", &filter.has_credits, &filter.credits_op, &filter.credits);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_float_filter("Rating: ", &filter.has_rating, &filter.rating_op, &filter.rating);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_int_filter("Capacity: ", &filter.has_capacity, &filter.capacity_op, &filter.capacity);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_int_filter("Enrolled: ", &filter.has_enrolled, &filter.enrolled_op, &filter.enrolled);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_semester(&filter.semester, &filter.has_semester);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_int_filter("Year: ", &filter.has_year, &filter.year_op, &filter.year);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_text_filter("Building contains: ",
                                      filter.building, sizeof filter.building, &filter.has_building);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }
    step = prompt_optional_text_filter("Room contains: ", filter.room, sizeof filter.room, &filter.has_room);
    if (step < 0) {
        printf("Search cancelled.\n");
        return;
    }

    if (filter_is_empty(&filter)) {
        printf("Choose at least one field. Nothing was searched.\n");
        return;
    }

    status = catalog_search(catalog, &filter, &indices, &count);
    if (status != COURSE_OK) {
        printf("%s\n", course_status_message(status));
        return;
    }
    printf("\n");
    print_matches(catalog, indices, count);
    if (count > 0) {
        act_on_search_result(catalog, path, dirty, indices, count);
    }
    free(indices);
}

static void sort_interactive(Catalog *catalog, const char *path, int *dirty) {
    int field_number;
    int order;
    SortField field;
    if (catalog_count(catalog) == 0) {
        printf("There are no courses stored yet.\n");
        return;
    }
    printf("\nSort by which field?\n");
    for (field = SORT_ID; field < SORT_FIELD_COUNT; field++) {
        printf(" %2d. %s\n", (int)field + 1, SORT_MENU_LABELS[field]);
    }
    if (!prompt_int_range("Field: ", 1, SORT_FIELD_COUNT, &field_number)) {
        printf("Sort cancelled.\n");
        return;
    }
    if (!prompt_int_range("Order (1 = ascending, 2 = descending): ", 1, 2, &order)) {
        printf("Sort cancelled.\n");
        return;
    }
    field = (SortField)(field_number - 1);
    catalog_sort(catalog, field, order == 2);
    printf("\nSorted by %s, %s.\n",
           SORT_MENU_LABELS[field],
           order == 2 ? "descending" : "ascending");
    print_catalog(catalog);
    persist_catalog(catalog, path, dirty);
}

static void print_menu(const Catalog *catalog, const char *path) {
    printf("\n========================================\n");
    printf(" Course Management  |  Group 3\n");
    printf("========================================\n");
    printf("File: %s\n", path);
    printf("%lu total courses.\n\n", (unsigned long)catalog_count(catalog));
    printf("  1. Create a course\n");
    printf("  2. Search courses\n");
    printf("  3. Edit a course\n");
    printf("  4. Delete a course\n");
    printf("  5. Sort courses\n");
    printf("  6. Show all courses\n");
    printf("  7. Show how many courses are stored\n");
    printf("  8. Save to file\n");
    printf("  9. Quit\n");
}

int run_interactive_session(Catalog *catalog, const char *path) {
    int dirty = 0;
    for (;;) {
        char buf[32];
        int choice;
        int rc;
        print_menu(catalog, path);
        rc = read_line("Choice: ", buf, sizeof buf);
        if (rc == 0) {
            break;
        }
        if (rc < 0 || !parse_strict_int(buf, &choice)) {
            printf("Enter a number from 1 to 9.\n");
            continue;
        }
        switch (choice) {
            case 1:
                create_course_interactive(catalog, path, &dirty);
                break;
            case 2:
                search_interactive(catalog, path, &dirty);
                break;
            case 3: {
                int id;
                if (catalog_count(catalog) == 0) {
                    printf("There are no courses stored yet.\n");
                    break;
                }
                if (!prompt_positive_id("Course ID to edit: ", &id)) {
                    printf("Edit cancelled.\n");
                    break;
                }
                edit_course_by_id(catalog, id, path, &dirty);
                break;
            }
            case 4: {
                int id;
                if (catalog_count(catalog) == 0) {
                    printf("There are no courses stored yet.\n");
                    break;
                }
                if (!prompt_positive_id("Course ID to delete: ", &id)) {
                    printf("Delete cancelled.\n");
                    break;
                }
                delete_course_by_id(catalog, id, path, &dirty, 1);
                break;
            }
            case 5:
                sort_interactive(catalog, path, &dirty);
                break;
            case 6:
                printf("\n");
                print_catalog(catalog);
                break;
            case 7:
                printf("%lu total courses.\n", (unsigned long)catalog_count(catalog));
                break;
            case 8:
                persist_catalog(catalog, path, &dirty);
                break;
            case 9:
                if (dirty) {
                    if (user_said_yes("Recent changes are not in the file. Save now? Type yes: ")) {
                        if (persist_catalog(catalog, path, &dirty) != 0) {
                            return 1;
                        }
                    }
                }
                printf("Goodbye.\n");
                return 0;
            default:
                printf("Enter a number from 1 to 9.\n");
                break;
        }
    }
    if (dirty) {
        fprintf(stderr, "Recent changes are not in the file.\n");
        return 1;
    }
    printf("\nGoodbye.\n");
    return 0;
}

static void apply_overrides(Course *target, const ProgramOptions *options) {
    if (options->field_set[FIELD_CODE]) {
        str_copy_trunc(target->code, sizeof target->code, options->draft.code);
    }
    if (options->field_set[FIELD_TITLE]) {
        str_copy_trunc(target->title, sizeof target->title, options->draft.title);
    }
    if (options->field_set[FIELD_FIRST]) {
        str_copy_trunc(target->instructor.first, sizeof target->instructor.first,
                       options->draft.instructor.first);
    }
    if (options->field_set[FIELD_LAST]) {
        str_copy_trunc(target->instructor.last, sizeof target->instructor.last,
                       options->draft.instructor.last);
    }
    if (options->field_set[FIELD_DEPARTMENT]) {
        target->department = options->draft.department;
    }
    if (options->field_set[FIELD_CREDITS]) {
        target->credits = options->draft.credits;
    }
    if (options->field_set[FIELD_RATING]) {
        target->rating = options->draft.rating;
    }
    if (options->field_set[FIELD_CAPACITY]) {
        target->capacity = options->draft.capacity;
    }
    if (options->field_set[FIELD_ENROLLED]) {
        target->enrolled = options->draft.enrolled;
    }
    if (options->field_set[FIELD_SEMESTER]) {
        target->semester = options->draft.semester;
    }
    if (options->field_set[FIELD_YEAR]) {
        target->year = options->draft.year;
    }
    if (options->field_set[FIELD_BUILDING]) {
        str_copy_trunc(target->location.building, sizeof target->location.building,
                       options->draft.location.building);
    }
    if (options->field_set[FIELD_ROOM]) {
        str_copy_trunc(target->location.room, sizeof target->location.room,
                       options->draft.location.room);
    }
}

static int cmd_count(const Catalog *catalog, const ProgramOptions *options) {
    printf("%lu total courses in %s\n",
           (unsigned long)catalog_count(catalog), options->file);
    return 0;
}

static int cmd_list(const Catalog *catalog, const ProgramOptions *options) {
    Catalog sorted;
    const Catalog *shown = catalog;
    if (options->has_sort) {
        if (catalog_clone(catalog, &sorted) != COURSE_OK) {
            fprintf(stderr, "Out of memory.\n");
            return 1;
        }
        catalog_sort(&sorted, options->sort_field, options->sort_desc);
        shown = &sorted;
        printf("Sorted by %s, %s.\n",
               sort_field_name(options->sort_field),
               options->sort_desc ? "descending" : "ascending");
    }
    print_catalog(shown);
    if (options->has_sort) {
        catalog_free(&sorted);
    }
    return 0;
}

static int cmd_search(const Catalog *catalog, const ProgramOptions *options) {
    size_t *indices = NULL;
    size_t count = 0;
    CourseStatus status = catalog_search(catalog, &options->filter, &indices, &count);
    if (status != COURSE_OK) {
        fprintf(stderr, "%s\n", course_status_message(status));
        return 1;
    }
    print_matches(catalog, indices, count);
    free(indices);
    return 0;
}

static int cmd_add(Catalog *catalog, const ProgramOptions *options) {
    Course course = options->draft;
    char error[200];
    course.id = catalog_next_id(catalog);
    course_normalize(&course);
    if (course_validate(&course, error, sizeof error) != COURSE_OK) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    if (catalog_code_exists(catalog, course.code, -1)) {
        fprintf(stderr, "A course with the code %s already exists.\n", course.code);
        return 1;
    }
    if (catalog_add(catalog, &course) != COURSE_OK) {
        fprintf(stderr, "Could not add the course.\n");
        return 1;
    }
    printf("Created course %d (%s).\n", course.id, course.code);
    print_course_detail(&course);
    return persist_catalog(catalog, options->file, NULL) == 0 ? 0 : 1;
}

static int cmd_edit(Catalog *catalog, const ProgramOptions *options) {
    Course *existing = catalog_find_by_id(catalog, options->id);
    Course updated;
    char error[200];
    if (existing == NULL) {
        fprintf(stderr, "No course with ID %d exists.\n", options->id);
        return 1;
    }
    updated = *existing;
    apply_overrides(&updated, options);
    course_normalize(&updated);
    if (course_validate(&updated, error, sizeof error) != COURSE_OK) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    if (catalog_code_exists(catalog, updated.code, updated.id)) {
        fprintf(stderr, "A course with the code %s already exists.\n", updated.code);
        return 1;
    }
    if (catalog_update(catalog, &updated) != COURSE_OK) {
        fprintf(stderr, "Could not update course %d.\n", options->id);
        return 1;
    }
    printf("Updated course %d.\n", options->id);
    print_course_detail(&updated);
    return persist_catalog(catalog, options->file, NULL) == 0 ? 0 : 1;
}

static int cmd_delete(Catalog *catalog, const ProgramOptions *options) {
    Course *existing = catalog_find_by_id(catalog, options->id);
    if (existing == NULL) {
        fprintf(stderr, "No course with ID %d exists.\n", options->id);
        return 1;
    }
    printf("Removing course %d (%s, %s).\n",
           existing->id, existing->code, existing->title);
    if (catalog_remove_by_id(catalog, options->id) != COURSE_OK) {
        fprintf(stderr, "Could not delete course %d.\n", options->id);
        return 1;
    }
    if (persist_catalog(catalog, options->file, NULL) != 0) {
        return 1;
    }
    printf("Deleted course %d.\n", options->id);
    return 0;
}

static int cmd_sort(Catalog *catalog, const ProgramOptions *options) {
    catalog_sort(catalog, options->sort_field, options->sort_desc);
    printf("Sorted by %s, %s.\n",
           sort_field_name(options->sort_field),
           options->sort_desc ? "descending" : "ascending");
    print_catalog(catalog);
    return persist_catalog(catalog, options->file, NULL) == 0 ? 0 : 1;
}

int run_command(Catalog *catalog, const ProgramOptions *options) {
    if (command_is(options, "count")) {
        return cmd_count(catalog, options);
    }
    if (command_is(options, "list")) {
        return cmd_list(catalog, options);
    }
    if (command_is(options, "search")) {
        return cmd_search(catalog, options);
    }
    if (command_is(options, "add")) {
        return cmd_add(catalog, options);
    }
    if (command_is(options, "edit")) {
        return cmd_edit(catalog, options);
    }
    if (command_is(options, "delete")) {
        return cmd_delete(catalog, options);
    }
    if (command_is(options, "sort")) {
        return cmd_sort(catalog, options);
    }
    fprintf(stderr, "Unknown command '%s'.\n",
            options->command == NULL ? "" : options->command);
    return 1;
}

void print_usage(void) {
    printf("Course Management\n\n");
    printf("Usage:\n");
    printf("  course_mgr                              Open the menu\n");
    printf("  course_mgr --file PATH                  Open the menu with another file\n");
    printf("  course_mgr count\n");
    printf("  course_mgr list [--sort FIELD] [--desc]\n");
    printf("  course_mgr search FILTERS\n");
    printf("  course_mgr add FIELDS\n");
    printf("  course_mgr edit --id ID FIELDS\n");
    printf("  course_mgr delete --id ID\n");
    printf("  course_mgr sort FIELD [--desc]\n\n");
    printf("Put --file PATH first when you want a different data file.\n\n");
    printf("Search and edit fields:\n");
    printf("  --id --code --title --first --last --department\n");
    printf("  --credits --rating --capacity --enrolled\n");
    printf("  --semester --year --building --room\n\n");
    printf("Numeric search filters take eq, gt, lt, ge, or le.\n");
    printf("  course_mgr search --department cs --credits ge 4 --rating gt 4 --semester fall\n");
    printf("  course_mgr search --first Ada\n");
    printf("  course_mgr list --sort rating --desc\n\n");
    printf("On Windows PowerShell, use ge/gt/lt/le/eq. The > symbol redirects output.\n\n");
    printf("Sort fields: id, code, title, first, last, department, credits, rating,\n");
    printf("             capacity, enrolled, semester, year, building, room\n\n");
    printf("Departments: computer_science, mathematics, physics, business,\n");
    printf("             engineering, literature\n");
    printf("Semesters:   fall, spring, summer\n");
}

static int known_command(const char *command) {
    return str_equal_ci(command, "count") || str_equal_ci(command, "list") ||
           str_equal_ci(command, "search") || str_equal_ci(command, "add") ||
           str_equal_ci(command, "edit") || str_equal_ci(command, "delete") ||
           str_equal_ci(command, "sort");
}

static int next_arg(int argc, char **argv, int *index, const char **out, const char *flag) {
    if (*index + 1 >= argc) {
        fprintf(stderr, "Missing value after %s.\n", flag);
        return 0;
    }
    *index += 1;
    *out = argv[*index];
    return 1;
}

static int mark_once(int *flag, const char *name) {
    if (*flag) {
        fprintf(stderr, "%s was given twice.\n", name);
        return 0;
    }
    *flag = 1;
    return 1;
}

static int store_text_flag(ProgramOptions *options, const char *value, const char *flag,
                           int field_index, char *draft_dest, size_t draft_len,
                           int *filter_flag, char *filter_dest, size_t filter_len) {
    char buf[320];
    if (strlen(value) >= sizeof buf) {
        fprintf(stderr, "%s is too long.\n", flag);
        return 0;
    }
    str_copy_trunc(buf, sizeof buf, value);
    str_trim(buf);
    if (buf[0] == '\0' || strchr(buf, '|') != NULL) {
        fprintf(stderr, "%s cannot be empty or contain '|'.\n", flag);
        return 0;
    }
    if (command_is(options, "search")) {
        if (strlen(buf) >= filter_len) {
            fprintf(stderr, "%s is too long.\n", flag);
            return 0;
        }
        if (!mark_once(filter_flag, flag)) {
            return 0;
        }
        str_copy_trunc(filter_dest, filter_len, buf);
        return 1;
    }
    if (command_is(options, "add") || command_is(options, "edit")) {
        if (strlen(buf) >= draft_len) {
            fprintf(stderr, "%s must be at most %u characters.\n",
                    flag, (unsigned)(draft_len - 1));
            return 0;
        }
        if (!mark_once(&options->field_set[field_index], flag)) {
            return 0;
        }
        str_copy_trunc(draft_dest, draft_len, buf);
        return 1;
    }
    fprintf(stderr, "%s is not used with this command.\n", flag);
    return 0;
}

static int read_int_value(int argc, char **argv, int *index, const char *flag,
                          const char *first, int searching, CompareOp *op, int *number) {
    if (searching) {
        if (parse_compare_op(first, op)) {
            const char *second;
            if (!next_arg(argc, argv, index, &second, flag)) {
                return 0;
            }
            if (!parse_strict_int(second, number)) {
                fprintf(stderr, "%s must be followed by a whole number.\n", flag);
                return 0;
            }
            return 1;
        }
        if (!parse_number_constraint_int(first, op, number)) {
            fprintf(stderr, "%s needs a whole number. Examples: 4, ge 4, gt 3.\n", flag);
            return 0;
        }
        return 1;
    }
    *op = CMP_EQ;
    if (!parse_strict_int(first, number)) {
        fprintf(stderr, "%s must be a whole number. Letters are not allowed.\n", flag);
        return 0;
    }
    return 1;
}

static int read_float_value(int argc, char **argv, int *index, const char *flag,
                            const char *first, int searching, CompareOp *op, float *number) {
    if (searching) {
        if (parse_compare_op(first, op)) {
            const char *second;
            if (!next_arg(argc, argv, index, &second, flag)) {
                return 0;
            }
            if (!parse_strict_float(second, number)) {
                fprintf(stderr, "%s must be followed by a number.\n", flag);
                return 0;
            }
            return 1;
        }
        if (!parse_number_constraint_float(first, op, number)) {
            fprintf(stderr, "%s needs a number. Examples: 4.5, gt 4, ge 3.\n", flag);
            return 0;
        }
        return 1;
    }
    *op = CMP_EQ;
    if (!parse_strict_float(first, number)) {
        fprintf(stderr, "%s must be a number. Letters are not allowed.\n", flag);
        return 0;
    }
    return 1;
}

static int store_department(ProgramOptions *options, const char *value) {
    Department department;
    if (!parse_department(value, &department)) {
        fprintf(stderr,
                "Unknown department '%s'.\n"
                "Use computer_science, mathematics, physics, business, engineering, or literature.\n",
                value);
        return 0;
    }
    if (command_is(options, "search")) {
        if (!mark_once(&options->filter.has_department, "--department")) {
            return 0;
        }
        options->filter.department = department;
        return 1;
    }
    if (command_is(options, "add") || command_is(options, "edit")) {
        if (!mark_once(&options->field_set[FIELD_DEPARTMENT], "--department")) {
            return 0;
        }
        options->draft.department = department;
        return 1;
    }
    fprintf(stderr, "--department is not used with this command.\n");
    return 0;
}

static int store_semester(ProgramOptions *options, const char *value) {
    Semester semester;
    if (!parse_semester(value, &semester)) {
        fprintf(stderr, "Unknown semester '%s'. Use fall, spring, or summer.\n", value);
        return 0;
    }
    if (command_is(options, "search")) {
        if (!mark_once(&options->filter.has_semester, "--semester")) {
            return 0;
        }
        options->filter.semester = semester;
        return 1;
    }
    if (command_is(options, "add") || command_is(options, "edit")) {
        if (!mark_once(&options->field_set[FIELD_SEMESTER], "--semester")) {
            return 0;
        }
        options->draft.semester = semester;
        return 1;
    }
    fprintf(stderr, "--semester is not used with this command.\n");
    return 0;
}

static int store_sort_field(ProgramOptions *options, const char *value) {
    SortField field;
    if (!parse_sort_field(value, &field)) {
        fprintf(stderr, "Unknown sort field '%s'.\n", value);
        return 0;
    }
    if (options->has_sort) {
        fprintf(stderr, "Sort field was given twice.\n");
        return 0;
    }
    options->sort_field = field;
    options->has_sort = 1;
    return 1;
}

static int finish_options(const ProgramOptions *options, int saw_desc, int saw_asc) {
    int index;
    int fields_set = 0;
    if (options->file == NULL || options->file[0] == '\0') {
        fprintf(stderr, "The data file path is empty.\n");
        return -1;
    }
    if (saw_desc && saw_asc) {
        fprintf(stderr, "Use either --desc or --asc, not both.\n");
        return -1;
    }
    if (options->interactive) {
        return 0;
    }
    for (index = 0; index < COURSE_FIELD_COUNT; index++) {
        fields_set += options->field_set[index];
    }

    if (command_is(options, "count")) {
        if (fields_set || options->has_id || options->has_sort || saw_desc ||
            !filter_is_empty(&options->filter)) {
            fprintf(stderr, "count does not take extra options.\n");
            return -1;
        }
        return 0;
    }
    if (command_is(options, "list")) {
        if (fields_set || options->has_id || !filter_is_empty(&options->filter)) {
            fprintf(stderr, "list only accepts --sort and --desc.\n");
            return -1;
        }
        if (saw_desc && !options->has_sort) {
            fprintf(stderr, "--desc needs a sort field. Example: list --sort title --desc\n");
            return -1;
        }
        return 0;
    }
    if (command_is(options, "search")) {
        if (fields_set || options->has_id || options->has_sort || saw_desc) {
            fprintf(stderr, "search accepts filters such as --title and --rating gt 4.\n");
            return -1;
        }
        if (filter_is_empty(&options->filter)) {
            fprintf(stderr, "search needs at least one filter. Example: search --last Lovelace\n");
            return -1;
        }
        return 0;
    }
    if (command_is(options, "add")) {
        if (options->has_id || options->has_sort || saw_desc || !filter_is_empty(&options->filter)) {
            fprintf(stderr, "add takes the course fields, and the ID is assigned for you.\n");
            return -1;
        }
        if (fields_set != COURSE_FIELD_COUNT) {
            fprintf(stderr, "add is missing:");
            for (index = 0; index < COURSE_FIELD_COUNT; index++) {
                if (!options->field_set[index]) {
                    fprintf(stderr, " %s", FIELD_FLAG_NAMES[index]);
                }
            }
            fprintf(stderr, "\n");
            return -1;
        }
        return 0;
    }
    if (command_is(options, "edit")) {
        if (options->has_sort || saw_desc || !filter_is_empty(&options->filter)) {
            fprintf(stderr, "edit takes --id and the fields you want to change.\n");
            return -1;
        }
        if (!options->has_id || fields_set == 0) {
            fprintf(stderr, "edit needs --id and at least one field to change.\n");
            return -1;
        }
        return 0;
    }
    if (command_is(options, "delete")) {
        if (fields_set || options->has_sort || saw_desc || !filter_is_empty(&options->filter)) {
            fprintf(stderr, "delete only accepts --id.\n");
            return -1;
        }
        if (!options->has_id) {
            fprintf(stderr, "delete needs --id.\n");
            return -1;
        }
        return 0;
    }
    if (command_is(options, "sort")) {
        if (fields_set || options->has_id || !filter_is_empty(&options->filter)) {
            fprintf(stderr, "sort only accepts a field and optional --desc.\n");
            return -1;
        }
        if (!options->has_sort) {
            fprintf(stderr, "sort needs a field. Example: sort rating --desc\n");
            return -1;
        }
        return 0;
    }
    fprintf(stderr, "Unknown command '%s'.\n", options->command);
    return -1;
}

int parse_program_options(int argc, char **argv, ProgramOptions *options) {
    int index;
    int saw_desc = 0;
    int saw_asc = 0;

    memset(options, 0, sizeof(*options));
    options->file = DEFAULT_DATA_FILE;
    options->interactive = 1;
    filter_init(&options->filter);

    for (index = 1; index < argc; index++) {
        if (strcmp(argv[index], "--help") == 0 || strcmp(argv[index], "-h") == 0 ||
            str_equal_ci(argv[index], "help")) {
            options->help_only = 1;
            return 0;
        }
    }

    index = 1;
    if (index < argc && strcmp(argv[index], "--file") == 0) {
        const char *path;
        if (!next_arg(argc, argv, &index, &path, "--file")) {
            return -1;
        }
        options->file = path;
        index++;
    }

    if (index < argc && argv[index][0] != '-') {
        options->command = argv[index];
        options->interactive = 0;
        index++;
        if (!known_command(options->command)) {
            fprintf(stderr, "Unknown command '%s'.\n", options->command);
            fprintf(stderr, "Commands: count, list, search, add, edit, delete, sort, help\n");
            return -1;
        }
    }

    for (; index < argc; index++) {
        const char *arg = argv[index];
        if (strcmp(arg, "--file") == 0) {
            const char *path;
            if (!next_arg(argc, argv, &index, &path, "--file")) {
                return -1;
            }
            options->file = path;
            continue;
        }
        if (options->interactive) {
            fprintf(stderr, "Unexpected argument '%s'. Run with no arguments to open the menu.\n", arg);
            return -1;
        }
        if (arg[0] != '-') {
            if (command_is(options, "sort") && store_sort_field(options, arg)) {
                continue;
            }
            if (command_is(options, "sort")) {
                return -1;
            }
            fprintf(stderr, "Unexpected argument '%s'.\n", arg);
            return -1;
        }
        if (strcmp(arg, "--desc") == 0) {
            saw_desc = 1;
            options->sort_desc = 1;
            continue;
        }
        if (strcmp(arg, "--asc") == 0) {
            saw_asc = 1;
            options->sort_desc = 0;
            continue;
        }
        if (strcmp(arg, "--sort") == 0 || strcmp(arg, "--by") == 0) {
            const char *value;
            if (!(command_is(options, "list") || command_is(options, "sort"))) {
                fprintf(stderr, "%s is used with list and sort.\n", arg);
                return -1;
            }
            if (!next_arg(argc, argv, &index, &value, arg) || !store_sort_field(options, value)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--id") == 0) {
            const char *value;
            CompareOp op;
            int number;
            int searching = command_is(options, "search");
            if (!(searching || command_is(options, "edit") || command_is(options, "delete"))) {
                fprintf(stderr, "--id is used with search, edit, and delete.\n");
                return -1;
            }
            if (!next_arg(argc, argv, &index, &value, "--id") ||
                !read_int_value(argc, argv, &index, "--id", value, searching, &op, &number)) {
                return -1;
            }
            if (searching) {
                if (!mark_once(&options->filter.has_id, "--id")) {
                    return -1;
                }
                options->filter.id_op = op;
                options->filter.id = number;
            } else {
                if (!mark_once(&options->has_id, "--id")) {
                    return -1;
                }
                if (number <= 0) {
                    fprintf(stderr, "Course ID must be a positive whole number.\n");
                    return -1;
                }
                options->id = number;
            }
            continue;
        }
        if (strcmp(arg, "--code") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--code") ||
                !store_text_flag(options, value, "--code", FIELD_CODE,
                                 options->draft.code, sizeof options->draft.code,
                                 &options->filter.has_code, options->filter.code,
                                 sizeof options->filter.code)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--title") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--title") ||
                !store_text_flag(options, value, "--title", FIELD_TITLE,
                                 options->draft.title, sizeof options->draft.title,
                                 &options->filter.has_title, options->filter.title,
                                 sizeof options->filter.title)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--first") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--first") ||
                !store_text_flag(options, value, "--first", FIELD_FIRST,
                                 options->draft.instructor.first, sizeof options->draft.instructor.first,
                                 &options->filter.has_first, options->filter.first,
                                 sizeof options->filter.first)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--last") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--last") ||
                !store_text_flag(options, value, "--last", FIELD_LAST,
                                 options->draft.instructor.last, sizeof options->draft.instructor.last,
                                 &options->filter.has_last, options->filter.last,
                                 sizeof options->filter.last)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--department") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--department") ||
                !store_department(options, value)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--semester") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--semester") ||
                !store_semester(options, value)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--building") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--building") ||
                !store_text_flag(options, value, "--building", FIELD_BUILDING,
                                 options->draft.location.building, sizeof options->draft.location.building,
                                 &options->filter.has_building, options->filter.building,
                                 sizeof options->filter.building)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--room") == 0) {
            const char *value;
            if (!next_arg(argc, argv, &index, &value, "--room") ||
                !store_text_flag(options, value, "--room", FIELD_ROOM,
                                 options->draft.location.room, sizeof options->draft.location.room,
                                 &options->filter.has_room, options->filter.room,
                                 sizeof options->filter.room)) {
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--credits") == 0 || strcmp(arg, "--capacity") == 0 ||
            strcmp(arg, "--enrolled") == 0 || strcmp(arg, "--year") == 0) {
            const char *value;
            CompareOp op;
            int number;
            int searching = command_is(options, "search");
            int *flag;
            CompareOp *stored_op;
            int *stored_number;
            int field_index;
            if (!next_arg(argc, argv, &index, &value, arg) ||
                !read_int_value(argc, argv, &index, arg, value, searching, &op, &number)) {
                return -1;
            }
            if (strcmp(arg, "--credits") == 0) {
                flag = &options->filter.has_credits;
                stored_op = &options->filter.credits_op;
                stored_number = &options->filter.credits;
                field_index = FIELD_CREDITS;
            } else if (strcmp(arg, "--capacity") == 0) {
                flag = &options->filter.has_capacity;
                stored_op = &options->filter.capacity_op;
                stored_number = &options->filter.capacity;
                field_index = FIELD_CAPACITY;
            } else if (strcmp(arg, "--enrolled") == 0) {
                flag = &options->filter.has_enrolled;
                stored_op = &options->filter.enrolled_op;
                stored_number = &options->filter.enrolled;
                field_index = FIELD_ENROLLED;
            } else {
                flag = &options->filter.has_year;
                stored_op = &options->filter.year_op;
                stored_number = &options->filter.year;
                field_index = FIELD_YEAR;
            }
            if (searching) {
                if (!mark_once(flag, arg)) {
                    return -1;
                }
                *stored_op = op;
                *stored_number = number;
            } else if (command_is(options, "add") || command_is(options, "edit")) {
                if (!mark_once(&options->field_set[field_index], arg)) {
                    return -1;
                }
                if (field_index == FIELD_CREDITS) {
                    options->draft.credits = number;
                } else if (field_index == FIELD_CAPACITY) {
                    options->draft.capacity = number;
                } else if (field_index == FIELD_ENROLLED) {
                    options->draft.enrolled = number;
                } else {
                    options->draft.year = number;
                }
            } else {
                fprintf(stderr, "%s is not used with this command.\n", arg);
                return -1;
            }
            continue;
        }
        if (strcmp(arg, "--rating") == 0) {
            const char *value;
            CompareOp op;
            float number;
            int searching = command_is(options, "search");
            if (!next_arg(argc, argv, &index, &value, "--rating") ||
                !read_float_value(argc, argv, &index, "--rating", value, searching, &op, &number)) {
                return -1;
            }
            if (searching) {
                if (!mark_once(&options->filter.has_rating, "--rating")) {
                    return -1;
                }
                options->filter.rating_op = op;
                options->filter.rating = number;
            } else if (command_is(options, "add") || command_is(options, "edit")) {
                if (!mark_once(&options->field_set[FIELD_RATING], "--rating")) {
                    return -1;
                }
                options->draft.rating = number;
            } else {
                fprintf(stderr, "--rating is not used with this command.\n");
                return -1;
            }
            continue;
        }
        fprintf(stderr, "Unknown option '%s'.\n", arg);
        return -1;
    }

    return finish_options(options, saw_desc, saw_asc);
}

int load_catalog_for_session(Catalog *catalog, const char *path) {
    char error[256];
    int status = storage_load(catalog, path, error, sizeof error);
    if (status == 1) {
        printf("No data file at %s yet. Starting with an empty catalog.\n", path);
        return 0;
    }
    if (status != 0) {
        fprintf(stderr, "Could not read %s: %s\n", path, error);
        return -1;
    }
    return 0;
}
