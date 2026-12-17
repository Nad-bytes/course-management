#include "cli.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    Catalog catalog;
    ProgramOptions options;
    int status;

    catalog_init(&catalog);

    if (parse_program_options(argc, argv, &options) != 0) {
        fprintf(stderr, "Run course_mgr --help to see the commands.\n");
        catalog_free(&catalog);
        return EXIT_FAILURE;
    }

    if (options.help_only) {
        print_usage();
        catalog_free(&catalog);
        return EXIT_SUCCESS;
    }

    if (load_catalog_for_session(&catalog, options.file) != 0) {
        catalog_free(&catalog);
        return EXIT_FAILURE;
    }

    if (options.interactive) {
        status = run_interactive_session(&catalog, options.file);
    } else {
        status = run_command(&catalog, &options);
    }

    catalog_free(&catalog);
    return status == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
