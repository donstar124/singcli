#ifndef SINGCLI_FETCHER_H
#define SINGCLI_FETCHER_H

#include "mem.h"

typedef enum {
    FETCH_OK = 0,
    FETCH_ERR_NULL_POINTER = -1,
    FETCH_ERR_CURL_INIT = -2,
    FETCH_ERR_NETWORK = -3,
    FETCH_ERR_FILE_OPEN = -4,
    FETCH_ERR_FILE_READ = -5,
    FETCH_ERR_BUFFER = -6,
} FetcherStatus;

/*
 * 通过 libcurl 从远程 URL 拉取 sing-box 配置并追加写入缓冲区
 *
 * 参数:
 *   url - 目标配置 URL（以 '\0' 结尾，支持 libcurl 支持的协议，如 http://、https://、file://）
 *   buf - 接收配置数据的目标缓冲区（需由调用方预先初始化）
 *
 * 行为:
 *   - 以追加方式写入 buf，不会清空 buf 中原有内容。
 *   - 默认启用重定向跟随（CURLOPT_FOLLOWLOCATION），单次请求总超时为 10 秒。
 *   - 发生错误时会向 stderr 输出错误信息。
 *
 * 调用规则:
 *   - 内部调用 curl_global_init() / curl_global_cleanup()，非线程安全，请勿多线程并发调用。
 *   - 写入总大小受 BUFFER_MAX_CAPACITY 限制；若中途失败（如网络错误或超出上限），
 *     buf 中可能已保留部分已写入数据，不会自动回滚。
 *   - 当前未校验 HTTP 状态码（4xx/5xx 响应体仍可能被写入并返回 FETCH_OK）。
 *   - 调用方负责在使用完毕后调用 buffer_destroy(buf) 释放缓冲区内存。
 *
 * 返回值:
 *   FETCH_OK               - 拉取并写入成功
 *   FETCH_ERR_NULL_POINTER - url 或 buf 为 nullptr
 *   FETCH_ERR_CURL_INIT    - libcurl 全局或句柄初始化失败
 *   FETCH_ERR_NETWORK      - libcurl 执行请求失败（网络、超时、协议或文件 URL 不存在等）
 *   FETCH_ERR_BUFFER       - 写入目标缓冲区失败（如超出 BUFFER_MAX_CAPACITY 或内存不足）
 */
FetcherStatus fetch_remote_sing_box_config(const char *url, Buffer *buf);

/*
 * 从本地文件读取 sing-box 配置并追加写入缓冲区
 *
 * 参数:
 *   path - 本地配置文件路径（以 '\0' 结尾）
 *   buf  - 接收配置数据的目标缓冲区（需由调用方预先初始化）
 *
 * 行为:
 *   - 以二进制只读模式（"rb"）按 4096 字节分块读取，并以追加方式写入 buf（不清空原有内容）。
 *   - 允许读取空文件（写入 0 字节并返回 FETCH_OK）。
 *   - 发生错误时会向 stderr 输出错误信息。
 *
 * 调用规则:
 *   - 写入总大小受 BUFFER_MAX_CAPACITY 限制；若中途失败（如 I/O 错误或超出上限），
 *     buf 中可能已保留前面分块写入的数据，不会自动回滚。
 *   - 调用方负责在使用完毕后调用 buffer_destroy(buf) 释放缓冲区内存。
 *
 * 返回值:
 *   FETCH_OK               - 读取并写入成功
 *   FETCH_ERR_NULL_POINTER - path 或 buf 为 nullptr
 *   FETCH_ERR_FILE_OPEN    - 打开本地文件失败
 *   FETCH_ERR_FILE_READ    - 读取本地文件时发生 I/O 错误
 *   FETCH_ERR_BUFFER       - 写入目标缓冲区失败（如超出 BUFFER_MAX_CAPACITY 或内存不足）
 */
FetcherStatus fetch_local_sing_box_config(const char *path, Buffer *buf);

#endif //SINGCLI_FETCHER_H