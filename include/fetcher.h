#ifndef SINGCLI_FETCHER_H
#define SINGCLI_FETCHER_H

#include "mem.h"

int fetch_remote_sing_box_config(const char *url, Buffer *buf);

int fetch_local_sing_box_config(const char *path, Buffer *buf);

#endif //SINGCLI_FETCHER_H