#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "filesystem/path_util.h"

int main(int argc, char *argv[]) {
    char config_path[PATH_MAX];
    if (singcli_path(PATH_CONFIG_CURRENT, config_path, sizeof(config_path)) != PATH_OK) {
        return EXIT_FAILURE;
    }
    printf("%s", config_path);
    return EXIT_SUCCESS;
}
