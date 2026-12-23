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
    if (buffer_append(buf, (const unsigned char *) data, total_size) != BUF_OK) {
        return 0;
    }

    return total_size;
}

FetcherStatus fetch_remote_sing_box_config(const char *url, Buffer *buf) {
    if (url == nullptr || buf == nullptr) {
        fprintf(stderr, "Invalid argument: url or buf is null.\n");
        return FETCH_ERR_NULL_POINTER;
    }

    FetcherStatus status = FETCH_OK;

    CURLcode res = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (res != CURLE_OK) {
        fprintf(stderr, "curl_global_init() failed: %s\n", curl_easy_strerror(res));
        return FETCH_ERR_CURL_INIT;
    }

    CURL *curl = curl_easy_init();
    if (curl == nullptr) {
        fprintf(stderr, "Initialization failed.\n");
        curl_global_cleanup();
        return FETCH_ERR_CURL_INIT;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, buffer_write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, buf);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        fprintf(stderr, "Request failed, %s\n", curl_easy_strerror(res));
        status = (res == CURLE_WRITE_ERROR) ? FETCH_ERR_BUFFER : FETCH_ERR_NETWORK;
    }

    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return status;
}

FetcherStatus fetch_local_sing_box_config(const char *path, Buffer *buf) {
    if (path == nullptr || buf == nullptr) {
        fprintf(stderr, "Invalid argument: path or buf is null.\n");
        return FETCH_ERR_NULL_POINTER;
    }

    FILE *fp = fopen(path, "rb");
    if (fp == nullptr) {
        fprintf(stderr, "Failed to open file %s: %s\n", path, strerror(errno));
        return FETCH_ERR_FILE_OPEN;
    }

    unsigned char chunk[4096];
    size_t n;
    while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        if (buffer_append(buf, chunk, n) != BUF_OK) {
            fprintf(stderr, "Failed to append file content to buffer.\n");
            fclose(fp);
            return FETCH_ERR_BUFFER;
        }
    }

    if (ferror(fp)) {
        fprintf(stderr, "Failed to read file %s: %s\n", path, strerror(errno));
        fclose(fp);
        return FETCH_ERR_FILE_READ;
    }

    fclose(fp);
    return FETCH_OK;
}