#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "path_util.h"

int main(int argc, char *argv[]) {
    char config_path[PATH_MAX];
    json_config_file_path(config_path, sizeof(config_path));
    printf("%s", config_path);
    return EXIT_SUCCESS;
}
