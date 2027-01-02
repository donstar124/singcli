#include "cli/help.h"
#include "config/config.h"
#include <string.h>

void cli_print_global_usage(FILE *out) {
    if (out == nullptr) {
        return;
    }
    fprintf(out,
            "Usage: singcli [command] [options]\n"
            "\n"
            "Commands:\n"
            "  init    Initialize or validate singcli.json\n"
            "  pull    Fetch, validate, and apply a sing-box subscription config\n"
            "  help    Show help for singcli or a specific command (e.g. 'singcli help pull')\n"
            "\n"
            "Options:\n"
            "  -h, --help    Show this help message\n");
}

void cli_print_init_usage(FILE *out) {
    if (out == nullptr) {
        return;
    }
    fprintf(out,
            "Usage: singcli init [-h|--help]\n"
            "\n"
            "Initialize or validate the local singcli.json configuration file.\n"
            "\n"
            "Options:\n"
            "  -h, --help    Show this help message\n");
}

void cli_print_pull_usage(FILE *out) {
    if (out == nullptr) {
        return;
    }
    fprintf(out,
            "Usage: singcli pull (-u|--url <url> | -f|--file <path>) [-p|--port <port>] [-t|--type <type>]\n"
            "\n"
            "Options:\n"
            "  -u, --url <url>    Fetch subscription config from remote URL\n"
            "  -f, --file <path>  Import subscription config from local file\n"
            "  -p, --port <port>  Local inbound port (1-65535, default: %u)\n"
            "  -t, --type <type>  Local inbound type (mixed|http|socks, default: mixed)\n"
            "  -h, --help         Show this help message\n",
            SINGCLI_DEFAULT_INBOUND_PORT);
}

int cli_help(int argc, char **argv) {
    if (argc <= 1 || argv == nullptr) {
        cli_print_global_usage(stdout);
        return 0;
    }

    if (argc > 2) {
        fprintf(stderr, "Too many arguments for help.\n\n");
        cli_print_global_usage(stderr);
        return 1;
    }

    const char *target = argv[1];
    if (strcmp(target, "init") == 0) {
        cli_print_init_usage(stdout);
        return 0;
    }
    if (strcmp(target, "pull") == 0) {
        cli_print_pull_usage(stdout);
        return 0;
    }
    if (strcmp(target, "help") == 0) {
        cli_print_global_usage(stdout);
        return 0;
    }

    fprintf(stderr, "Unknown command for help: %s\n\n", target);
    cli_print_global_usage(stderr);
    return 1;
}
