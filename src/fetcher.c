#include "fetcher.h"
#include <stdio.h>
#include <stdlib.h>
#include <curl/curl.h>

int fetch_remote_sing_box_config(char *url) {
    int status = EXIT_SUCCESS;

    CURLcode res = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (res != CURLE_OK) {
        fprintf(stderr, "curl_global_init() failed: %s\n", curl_easy_strerror(res));
        return EXIT_FAILURE;
    }

    CURL *curl = curl_easy_init();
    if (curl == NULL) {
        fprintf(stderr, "Initialization failed.\n");
        curl_global_cleanup();
        return EXIT_FAILURE;
    }

    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url);
        // 暂时输出到终端，等待json解析器开发完成后补齐
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, stdout);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
        res = curl_easy_perform(curl);
        if (res != CURLE_OK) {
            fprintf(stderr, "Request failed, %s\n", curl_easy_strerror(res));
            status = EXIT_FAILURE;
        }
        curl_easy_cleanup(curl);
    }

    curl_global_cleanup();
    return status;
}