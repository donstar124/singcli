#ifndef DEMO_FETCHER_H
#define DEMO_FETCHER_H

#include "mem.h"

int fetch_remote_sing_box_config(const char *url, Buffer *buf);

int fetch_local_sing_box_config(const char *path, Buffer *buf);

#endif //DEMO_FETCHER_H