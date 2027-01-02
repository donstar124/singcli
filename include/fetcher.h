#ifndef SINGCLI_FETCHER_H
#define SINGCLI_FETCHER_H

#include "mem.h"

/**
 * @brief fetcher 模块操作状态码。
 */
typedef enum {
    FETCH_OK = 0,               /**< 拉取/读取成功 */
    FETCH_ERR_NULL_POINTER = -1,/**< 传入了非法的空指针 */
    FETCH_ERR_CURL_INIT = -2,   /**< libcurl 全局或句柄初始化失败 */
    FETCH_ERR_NETWORK = -3,     /**< libcurl 执行请求失败 */
    FETCH_ERR_FILE_OPEN = -4,   /**< 打开本地文件失败 */
    FETCH_ERR_FILE_READ = -5,   /**< 读取本地文件时发生 I/O 错误 */
    FETCH_ERR_BUFFER = -6,      /**< 写入目标缓冲区失败（超上限或 OOM） */
    FETCH_ERR_HTTP = -7,        /**< HTTP 响应返回错误状态码（>= 400） */
} FetcherStatus;

/**
 * @brief 通过 libcurl 从远程 URL 拉取订阅配置并追加写入缓冲区。
 *
 * 默认启用重定向跟随（CURLOPT_FOLLOWLOCATION）与 HTTP 错误拦截（CURLOPT_FAILONERROR），
 * 单次请求总超时为 10 秒；以追加方式写入 buf，不会清空 buf 中原有内容；发生错误时会向 stderr 输出错误信息。
 *
 * @param url 目标订阅 URL（以 '\0' 结尾，支持 libcurl 支持的协议，如 http://、https://、file://）。
 * @param buf 接收订阅数据的目标缓冲区（需由调用方预先初始化）。
 * @retval FETCH_OK               拉取并写入成功。
 * @retval FETCH_ERR_NULL_POINTER url 或 buf 为 nullptr。
 * @retval FETCH_ERR_CURL_INIT    libcurl 全局或句柄初始化失败。
 * @retval FETCH_ERR_NETWORK      libcurl 执行请求失败（网络、超时、协议或文件 URL 不存在等）。
 * @retval FETCH_ERR_HTTP         HTTP 响应状态码 >= 400（会在 stderr 打印具体状态码，且不写入错误页正文）。
 * @retval FETCH_ERR_BUFFER       写入目标缓冲区失败（如超出 BUFFER_MAX_CAPACITY 或内存不足）。
 * @warning 内部调用 curl_global_init() / curl_global_cleanup()，非线程安全，请勿多线程并发调用。
 * @note 写入总大小受 BUFFER_MAX_CAPACITY 限制；若中途失败，buf 中可能已保留部分已写入数据，不会自动回滚。
 * @note 调用方负责在使用完毕后调用 buffer_destroy(buf) 释放缓冲区内存。
 */
FetcherStatus fetch_remote_subscription(const char *url, Buffer *buf);

/**
 * @brief 从本地文件读取订阅配置并追加写入缓冲区。
 *
 * 以二进制只读模式（"rb"）按 4096 字节分块读取，并以追加方式写入 buf（不清空原有内容）；
 * 允许读取空文件（写入 0 字节并返回 FETCH_OK）；发生错误时会向 stderr 输出错误信息。
 *
 * @param path 本地订阅配置文件路径（以 '\0' 结尾）。
 * @param buf  接收订阅数据的目标缓冲区（需由调用方预先初始化）。
 * @retval FETCH_OK               读取并写入成功。
 * @retval FETCH_ERR_NULL_POINTER path 或 buf 为 nullptr。
 * @retval FETCH_ERR_FILE_OPEN    打开本地文件失败。
 * @retval FETCH_ERR_FILE_READ    读取本地文件时发生 I/O 错误。
 * @retval FETCH_ERR_BUFFER       写入目标缓冲区失败（如超出 BUFFER_MAX_CAPACITY 或内存不足）。
 * @note 写入总大小受 BUFFER_MAX_CAPACITY 限制；若中途失败，buf 中可能已保留前面分块写入的数据，不会自动回滚。
 * @note 调用方负责在使用完毕后调用 buffer_destroy(buf) 释放缓冲区内存。
 */
FetcherStatus fetch_local_subscription(const char *path, Buffer *buf);

#endif //SINGCLI_FETCHER_H
