#include "path_util.h"
#include <stdio.h>

int sing_box_path(char *out, size_t max_length) {

    char *base = getenv("XDG_CONFIG_HOME");
    char *relative_path = "/singcli/current.json";

    if (base == NULL || base[0] == '\0') {
        base = getenv("HOME");
        relative_path = "/.config/singcli/current.json";
    }

    if (base == NULL) {
        fprintf(stderr, "environment variable XDG_CONFIG_HOME or HOME not set\n");
        return 1;
    }

    int ret = snprintf(out, max_length, "%s%s", base, relative_path);

    if (ret >= max_length) {
        fprintf(stderr, "buffer overflow.\n");
        return 1;
    }
    else if (ret < 0) {
        fprintf(stderr, "snprintf error.\n");
        return 1;
    }

    return 0;
}