#include "cli/init.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "--init") == 0)) {
        return cli_init() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    fprintf(stderr, "Unknown option: %s\n", argv[1]);
    fprintf(stderr, "Usage: singcli [--init]\n");
    return EXIT_FAILURE;
}
