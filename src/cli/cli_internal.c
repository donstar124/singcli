#include "cli_internal.h"
#include <ctype.h>
#include <string.h>
#include <strings.h>

bool cli_confirm(const char *prompt, const bool default_yes, FILE *in, FILE *out) {
    if (in == nullptr || out == nullptr) {
        return default_yes;
    }

    const char *hint = default_yes ? "[Y/n]" : "[y/N]";
    fprintf(out, "%s %s: ", prompt != nullptr ? prompt : "Continue?", hint);
    fflush(out);

    char line[64];
    if (fgets(line, sizeof(line), in) == nullptr) {
        // 遇到 EOF（如非交互管道）或读取失败时采用默认值
        return default_yes;
    }

    // 若输入行超过缓冲区大小（不含 '\n'），排空本行剩余字符避免污染后续读取
    if (strchr(line, '\n') == nullptr) {
        int ch;
        while ((ch = fgetc(in)) != '\n' && ch != EOF) {
        }
    }

    // 去除首尾空白字符
    char *start = line;
    while (*start != '\0' && isspace((unsigned char) *start)) {
        start++;
    }

    size_t len = strlen(start);
    while (len > 0 && isspace((unsigned char) start[len - 1])) {
        start[--len] = '\0';
    }

    if (len == 0) {
        return default_yes;
    }

    if (strcasecmp(start, "y") == 0 || strcasecmp(start, "yes") == 0) {
        return true;
    }

    if (strcasecmp(start, "n") == 0 || strcasecmp(start, "no") == 0) {
        return false;
    }

    return default_yes;
}

const char *cli_config_status_str(const ConfigStatus status) {
    switch (status) {
        case CONFIG_OK:
            return "ok";
        case CONFIG_ERR_NULL_POINTER:
            return "null pointer";
        case CONFIG_ERR_EMPTY:
            return "config file is empty";
        case CONFIG_ERR_SYNTAX:
            return "invalid JSON syntax";
        case CONFIG_ERR_INVALID_STRUCTURE:
            return "invalid config structure or field type";
        case CONFIG_ERR_UNSUPPORTED_VERSION:
            return "unsupported schema_version";
        case CONFIG_ERR_INVALID_ARG:
            return "invalid config field value";
        case CONFIG_ERR_OUT_OF_MEMORY:
            return "out of memory";
        case CONFIG_ERR_BUFFER:
            return "config exceeds buffer capacity";
        default:
            return "unknown error";
    }
}
