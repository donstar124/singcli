#include "config.h"

SingcliConfig config_init(void) {
    const SingcliConfig config = {
        .schema_version = SINGCLI_CONFIG_SCHEMA_VERSION,
        .subscription = {
            .type = SUB_NONE,
            .location = nullptr,
            .updated_at = 0,
        },
    };
    return config;
}
