#include "path_util.h"
#include <stdlib.h>
#include <stdio.h>

int json_config_file_path(char *out, size_t max_length) {

    char *base = getenv("XDG_CONFIG_HOME");
    char *relative_path = "/singcli/current.json";

    if (base == NULL || base[0] == '\0') {
        base = getenv("HOME");
        relative_path = "/.config/singcli/current.json";
    }

    if (base == NULL) {
        fprintf(stderr, "environment variable XDG_CONFIG_HOME or HOME not set\n");
        return EXIT_FAILURE;
    }

    int ret = snprintf(out, max_length, "%s%s", base, relative_path);

    if (ret >= max_length) {
        fprintf(stderr, "buffer overflow.\n");
        return EXIT_FAILURE;
    }
    else if (ret < 0) {
        fprintf(stderr, "snprintf error.\n");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}