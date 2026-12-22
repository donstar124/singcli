#include "fetcher.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <curl/curl.h>

// libcurl 写入回调函数
static size_t buffer_write_callback(const char *data, const size_t size, const size_t nmemb, void *userdata) {
    if (userdata == nullptr) {
        return 0;
    }

    if (size != 0 && nmemb > SIZE_MAX / size) {
        return 0;
    }

    const size_t total_size = size * nmemb;
    if (total_size == 0) {
        return 0;
    }

    if (data == nullptr) {
        return 0;
    }

    Buffer *buf = userdata;
    if (buffer_append(buf, (const unsigned char *) data, total_size) != 0) {
        return 0;
    }

    return total_size;
}

int fetch_remote_sing_box_config(const char *url, Buffer *buf) {
    if (url == nullptr || buf == nullptr) {
        fprintf(stderr, "Invalid argument: url or buf is null.\n");
        return 1;
    }

    int status = 0;

    CURLcode res = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (res != CURLE_OK) {
        fprintf(stderr, "curl_global_init() failed: %s\n", curl_easy_strerror(res));
        return 1;
    }

    CURL *curl = curl_easy_init();
    if (curl == nullptr) {
        fprintf(stderr, "Initialization failed.\n");
        curl_global_cleanup();
        return 1;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, buffer_write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, buf);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        fprintf(stderr, "Request failed, %s\n", curl_easy_strerror(res));
        status = 1;
    }

    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return status;
}

int fetch_local_sing_box_config(const char *path, Buffer *buf) {
    if (path == nullptr || buf == nullptr) {
        fprintf(stderr, "Invalid argument: path or buf is null.\n");
        return 1;
    }

    FILE *fp = fopen(path, "rb");
    if (fp == nullptr) {
        fprintf(stderr, "Failed to open file %s: %s\n", path, strerror(errno));
        return 1;
    }

    unsigned char chunk[4096];
    size_t n;
    while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        if (buffer_append(buf, chunk, n) != 0) {
            fprintf(stderr, "Failed to append file content to buffer.\n");
            fclose(fp);
            return 1;
        }
    }

    if (ferror(fp)) {
        fprintf(stderr, "Failed to read file %s: %s\n", path, strerror(errno));
        fclose(fp);
        return 1;
    }

    fclose(fp);
    return 0;
}