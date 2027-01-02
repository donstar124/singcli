#include "fetcher.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <curl/curl.h>

/**
 * @brief libcurl 数据接收回调：将每次收到的数据块追加写入目标 Buffer。
 *
 * 按 libcurl 约定，返回值必须等于 size * nmemb；返回其他值（如 0）会中止传输并产生 CURLE_WRITE_ERROR。
 *
 * @param data     本次收到的数据块指针。
 * @param size     单个元素字节数。
 * @param nmemb    元素个数。
 * @param userdata 调用方传入的目标 Buffer * 指针。
 * @return 实际消费的字节数；返回 0 通知 libcurl 中止传输。
 */
static size_t buffer_write_callback(const char *data, const size_t size, const size_t nmemb, void *userdata) {
    if (userdata == nullptr) {
        return 0;
    }

    // 乘法溢出保护，防止 size * nmemb 绕回导致写入错误长度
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

    // 追加失败（如超上限或 OOM）时返回 0，通知 libcurl 立即中止传输
    Buffer *buf = userdata;
    if (buffer_append(buf, (const unsigned char *) data, total_size) != BUF_OK) {
        return 0;
    }

    // 返回已处理的完整字节数，告知 libcurl 继续接收后续数据
    return total_size;
}

FetcherStatus fetch_remote_subscription(const char *url, Buffer *buf) {
    if (url == nullptr || buf == nullptr) {
        fprintf(stderr, "Invalid argument: url or buf is null.\n");
        return FETCH_ERR_NULL_POINTER;
    }

    FetcherStatus status = FETCH_OK;

    // 初始化 libcurl 全局环境（注意：curl_global_init 非线程安全）
    CURLcode res = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (res != CURLE_OK) {
        fprintf(stderr, "curl_global_init() failed: %s\n", curl_easy_strerror(res));
        return FETCH_ERR_CURL_INIT;
    }

    CURL *curl = curl_easy_init();
    if (curl == nullptr) {
        fprintf(stderr, "Initialization failed.\n");
        // 句柄创建失败时，必须配对清理上面已初始化的全局环境
        curl_global_cleanup();
        return FETCH_ERR_CURL_INIT;
    }

    // 配置请求地址与流式写入回调，将 buf 作为 userdata 传入回调
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, buffer_write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, buf);
    // 自动跟随 3xx 重定向，拦截 >= 400 的 HTTP 错误响应，并限制单次请求最长耗时 10 秒以防卡死
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        if (res == CURLE_HTTP_RETURNED_ERROR) {
            long http_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
            fprintf(stderr, "Request failed, HTTP status code: %ld (%s)\n",
                    http_code, curl_easy_strerror(res));
            status = FETCH_ERR_HTTP;
        } else {
            fprintf(stderr, "Request failed, %s\n", curl_easy_strerror(res));
            // 回调写入缓冲区失败会触发 CURLE_WRITE_ERROR，据此区分缓冲区错误与网络错误
            status = (res == CURLE_WRITE_ERROR) ? FETCH_ERR_BUFFER : FETCH_ERR_NETWORK;
        }
    }

    // 无论请求成功与否，统一释放句柄与全局资源
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return status;
}

FetcherStatus fetch_local_subscription(const char *path, Buffer *buf) {
    if (path == nullptr || buf == nullptr) {
        fprintf(stderr, "Invalid argument: path or buf is null.\n");
        return FETCH_ERR_NULL_POINTER;
    }

    // 使用二进制模式（"rb"）读取，保留原始字节内容不做换行符转换
    FILE *fp = fopen(path, "rb");
    if (fp == nullptr) {
        fprintf(stderr, "Failed to open file %s: %s\n", path, strerror(errno));
        return FETCH_ERR_FILE_OPEN;
    }

    // 按 4 KiB 分块读取并追加，避免在未知文件大小前预先分配过大内存
    unsigned char chunk[4096];
    size_t n;
    while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        if (buffer_append(buf, chunk, n) != BUF_OK) {
            fprintf(stderr, "Failed to append file content to buffer.\n");
            fclose(fp);
            return FETCH_ERR_BUFFER;
        }
    }

    // fread 返回 0 可能是到达 EOF，也可能是 I/O 错误，需通过 ferror 区分
    if (ferror(fp)) {
        fprintf(stderr, "Failed to read file %s: %s\n", path, strerror(errno));
        fclose(fp);
        return FETCH_ERR_FILE_READ;
    }

    fclose(fp);
    return FETCH_OK;
}