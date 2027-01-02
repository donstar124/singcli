#include "config/sb_config.h"
#include "vendor/yyjson.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/**
 * @brief 辅助函数：若 err_out 非空，则将错误文本追加写入 err_out。
 *
 * @param err_out 目标错误信息缓冲区，允许为 nullptr。
 * @param msg     待追加的以 '\0' 结尾错误描述字符串。
 */
static void append_error_message(Buffer *err_out, const char *msg) {
    if (err_out == nullptr || msg == nullptr) {
        return;
    }
    (void) buffer_append(err_out, (const unsigned char *) msg, strlen(msg));
}

/**
 * @brief 辅助函数：为文件描述符附加指定标志（如 O_NONBLOCK 或 FD_CLOEXEC）。
 *
 * @param fd      目标文件描述符。
 * @param cmd_get 读取标志的 fcntl 命令（如 F_GETFL / F_GETFD）。
 * @param cmd_set 设置标志的 fcntl 命令（如 F_SETFL / F_SETFD）。
 * @param flag    需要附加的标志位。
 * @return fcntl 执行结果，失败时返回 -1。
 */
static int set_fd_flag(const int fd, const int cmd_get, const int cmd_set, const int flag) {
    const int cur = fcntl(fd, cmd_get);
    if (cur < 0) {
        return -1;
    }
    return fcntl(fd, cmd_set, cur | flag);
}

/**
 * @brief 辅助函数：使用 yyjson 解析 buf 缓冲区，成功时通过 doc_out 返回文档句柄。
 *
 * @param buf     待解析的配置缓冲区。
 * @param doc_out 接收解析后 yyjson_doc * 的输出指针（调用方负责调用 yyjson_doc_free()）。
 * @param err_out 可选错误信息输出缓冲区。
 * @return 解析状态码 SbConfigStatus。
 */
static SbConfigStatus parse_json_doc(const Buffer *buf, yyjson_doc **doc_out, Buffer *err_out) {
    if (buf == nullptr || doc_out == nullptr) {
        append_error_message(err_out, "invalid argument: buf is null");
        return SB_CFG_ERR_NULL_POINTER;
    }

    if (buf->data == nullptr || buf->size == 0) {
        append_error_message(err_out, "empty json input");
        return SB_CFG_ERR_EMPTY;
    }

    // 启用 sing-box 支持的 JSONC 特性；不开启 YYJSON_READ_ALLOW_BOM（sing-box 不支持 BOM）
    // 且不开启 YYJSON_READ_INSITU，确保不修改 buf->data
    const yyjson_read_flag flags = YYJSON_READ_ALLOW_COMMENTS
                                   | YYJSON_READ_ALLOW_TRAILING_COMMAS;

    yyjson_read_err err = {0};
    // yyjson_read_opts 未设置 YYJSON_READ_INSITU 时保证只读，此处仅去除 const 以匹配其接口签名
    yyjson_doc *doc = yyjson_read_opts((char *) buf->data, buf->size, flags, nullptr, &err);
    if (doc == nullptr) {
        char msg_buf[256];
        const char *detail = (err.msg != nullptr) ? err.msg : "unknown error";
        const int written = snprintf(msg_buf, sizeof(msg_buf),
                                     "json syntax error at byte %zu: %s", err.pos, detail);
        if (written > 0) {
            append_error_message(err_out, msg_buf);
        }

        if (err.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
            return SB_CFG_ERR_OUT_OF_MEMORY;
        }
        if (err.code == YYJSON_READ_ERROR_EMPTY_CONTENT) {
            return SB_CFG_ERR_EMPTY;
        }
        return SB_CFG_ERR_SYNTAX;
    }

    *doc_out = doc;
    return SB_CFG_OK;
}

SbConfigStatus sb_config_validate_syntax(const Buffer *buf, Buffer *err_out) {
    yyjson_doc *doc = nullptr;
    const SbConfigStatus status = parse_json_doc(buf, &doc, err_out);
    if (status != SB_CFG_OK) {
        return status;
    }

    // 仅做语法校验，解析成功后立即释放文档树
    yyjson_doc_free(doc);
    return SB_CFG_OK;
}

SbConfigStatus sb_config_cli_check(const Buffer *buf, Buffer *err_out) {
    if (buf == nullptr) {
        append_error_message(err_out, "invalid argument: buf is null");
        return SB_CFG_ERR_NULL_POINTER;
    }

    if (buf->data == nullptr || buf->size == 0) {
        append_error_message(err_out, "empty json input");
        return SB_CFG_ERR_EMPTY;
    }

    // stdin_pipe: 父 -> 子传递配置；output_pipe: 子 -> 父收集 stdout/stderr；
    // exec_pipe: 带 FD_CLOEXEC，仅在子进程 execvp 失败时传回 errno，用于区分启动失败与校验失败
    int stdin_pipe[2] = {-1, -1};
    int output_pipe[2] = {-1, -1};
    int exec_pipe[2] = {-1, -1};

    if (pipe(stdin_pipe) != 0) {
        append_error_message(err_out, "failed to create stdin pipe");
        return SB_CFG_ERR_EXEC;
    }

    if (pipe(output_pipe) != 0) {
        close(stdin_pipe[0]);
        close(stdin_pipe[1]);
        append_error_message(err_out, "failed to create output pipe");
        return SB_CFG_ERR_EXEC;
    }

    if (pipe(exec_pipe) != 0
        || set_fd_flag(exec_pipe[0], F_GETFD, F_SETFD, FD_CLOEXEC) != 0
        || set_fd_flag(exec_pipe[1], F_GETFD, F_SETFD, FD_CLOEXEC) != 0) {
        close(stdin_pipe[0]);
        close(stdin_pipe[1]);
        close(output_pipe[0]);
        close(output_pipe[1]);
        if (exec_pipe[0] >= 0) close(exec_pipe[0]);
        if (exec_pipe[1] >= 0) close(exec_pipe[1]);
        append_error_message(err_out, "failed to create exec status pipe");
        return SB_CFG_ERR_EXEC;
    }

    const pid_t pid = fork();
    if (pid < 0) {
        close(stdin_pipe[0]);
        close(stdin_pipe[1]);
        close(output_pipe[0]);
        close(output_pipe[1]);
        close(exec_pipe[0]);
        close(exec_pipe[1]);
        append_error_message(err_out, "failed to fork sing-box process");
        return SB_CFG_ERR_EXEC;
    }

    if (pid == 0) {
        // 子进程：关闭不需要的管道端，将 stdin / stdout / stderr 重定向到对应管道
        close(stdin_pipe[1]);
        close(output_pipe[0]);
        close(exec_pipe[0]);

        if (dup2(stdin_pipe[0], STDIN_FILENO) < 0
            || dup2(output_pipe[1], STDOUT_FILENO) < 0
            || dup2(output_pipe[1], STDERR_FILENO) < 0) {
            const int err_no = errno;
            (void) write(exec_pipe[1], &err_no, sizeof(err_no));
            _exit(127);
        }

        close(stdin_pipe[0]);
        close(output_pipe[1]);

        char *const argv[] = {"sing-box", "check", "--disable-color", "-c", "stdin", nullptr};
        execvp("sing-box", argv);

        // execvp 仅在失败时返回：把 errno 传回父进程并用 _exit 避免刷新父进程 stdio 缓冲
        const int err_no = errno;
        (void) write(exec_pipe[1], &err_no, sizeof(err_no));
        close(exec_pipe[1]);
        _exit(127);
    }

    // 父进程：关闭子进程侧管道端
    close(stdin_pipe[0]);
    close(output_pipe[1]);
    close(exec_pipe[1]);

    // 将读写端设为非阻塞，配合 poll 同时收发数据，防止配置或报错超过管道缓冲时死锁
    (void) set_fd_flag(stdin_pipe[1], F_GETFL, F_SETFL, O_NONBLOCK);
    (void) set_fd_flag(output_pipe[0], F_GETFL, F_SETFL, O_NONBLOCK);

    // 临时忽略 SIGPIPE，防止子进程提前退出时父进程 write 管道触发信号崩溃
    struct sigaction sa_ignore = {0};
    struct sigaction sa_old = {0};
    sa_ignore.sa_handler = SIG_IGN;
    sigemptyset(&sa_ignore.sa_mask);
    const bool sigpipe_saved = (sigaction(SIGPIPE, &sa_ignore, &sa_old) == 0);

    size_t written_total = 0;
    int stdin_fd = stdin_pipe[1];
    int output_fd = output_pipe[0];
    bool io_error = false;
    bool err_buf_full = false;

    while (stdin_fd >= 0 || output_fd >= 0) {
        struct pollfd fds[2];
        nfds_t nfds = 0;
        int stdin_idx = -1;
        int output_idx = -1;

        if (stdin_fd >= 0) {
            stdin_idx = (int) nfds;
            fds[nfds].fd = stdin_fd;
            fds[nfds].events = POLLOUT;
            fds[nfds].revents = 0;
            nfds++;
        }
        if (output_fd >= 0) {
            output_idx = (int) nfds;
            fds[nfds].fd = output_fd;
            fds[nfds].events = POLLIN;
            fds[nfds].revents = 0;
            nfds++;
        }

        const int ready = poll(fds, nfds, -1);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            io_error = true;
            break;
        }

        // 优先排空子进程输出管道，避免子进程阻塞在写 stderr
        if (output_idx >= 0 && (fds[output_idx].revents & (POLLIN | POLLHUP | POLLERR))) {
            unsigned char chunk[4096];
            for (;;) {
                const ssize_t n = read(output_fd, chunk, sizeof(chunk));
                if (n > 0) {
                    // err_out 写满时仍继续排空管道，防止阻塞子进程
                    if (err_out != nullptr && !err_buf_full) {
                        if (buffer_append(err_out, chunk, (size_t) n) != BUF_OK) {
                            err_buf_full = true;
                        }
                    }
                } else if (n == 0) {
                    close(output_fd);
                    output_fd = -1;
                    break;
                } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                } else if (errno == EINTR) {
                    continue;
                } else {
                    io_error = true;
                    close(output_fd);
                    output_fd = -1;
                    break;
                }
            }
        }

        // 向子进程 stdin 管道持续写入配置内容，写完后关闭写端发送 EOF
        if (stdin_idx >= 0 && (fds[stdin_idx].revents & (POLLOUT | POLLERR | POLLHUP))) {
            for (;;) {
                const ssize_t n = write(stdin_fd, buf->data + written_total, buf->size - written_total);
                if (n > 0) {
                    written_total += (size_t) n;
                    if (written_total == buf->size) {
                        close(stdin_fd);
                        stdin_fd = -1;
                        break;
                    }
                } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                    break;
                } else if (n < 0 && errno == EINTR) {
                    continue;
                } else {
                    // 子进程提前关闭 stdin（EPIPE）时不视为父进程致命错误，关闭写端后继续读完报错并 waitpid
                    if (n < 0 && errno != EPIPE) {
                        io_error = true;
                    }
                    close(stdin_fd);
                    stdin_fd = -1;
                    break;
                }
            }
        }
    }

    if (stdin_fd >= 0) {
        close(stdin_fd);
    }
    if (output_fd >= 0) {
        close(output_fd);
    }

    if (sigpipe_saved) {
        (void) sigaction(SIGPIPE, &sa_old, nullptr);
    }

    // 检查子进程 execvp 是否失败：若 exec_pipe 读到 errno 则说明 sing-box 未成功启动
    int child_exec_errno = 0;
    ssize_t exec_read = 0;
    do {
        exec_read = read(exec_pipe[0], &child_exec_errno, sizeof(child_exec_errno));
    } while (exec_read < 0 && errno == EINTR);
    close(exec_pipe[0]);

    // 必须回收子进程，避免产生僵尸进程
    int wstatus = 0;
    pid_t waited;
    do {
        waited = waitpid(pid, &wstatus, 0);
    } while (waited < 0 && errno == EINTR);

    if (exec_read > 0) {
        char msg_buf[256];
        const int written = snprintf(msg_buf, sizeof(msg_buf),
                                     "failed to execute sing-box: %s", strerror(child_exec_errno));
        if (written > 0) {
            append_error_message(err_out, msg_buf);
        }
        return SB_CFG_ERR_EXEC;
    }

    if (waited < 0 || io_error) {
        append_error_message(err_out, "failed while communicating with sing-box process");
        return SB_CFG_ERR_EXEC;
    }

    if (WIFEXITED(wstatus) && WEXITSTATUS(wstatus) == 0) {
        return SB_CFG_OK;
    }

    return SB_CFG_ERR_CHECK_FAILED;
}

SbConfigStatus sb_config_check(const Buffer *buf, Buffer *err_out) {
    yyjson_doc *doc = nullptr;
    const SbConfigStatus parse_status = parse_json_doc(buf, &doc, err_out);
    if (parse_status != SB_CFG_OK) {
        return parse_status;
    }

    yyjson_val *root = yyjson_doc_get_root(doc);
    if (!yyjson_is_obj(root)) {
        append_error_message(err_out, "config root must be a json object");
        yyjson_doc_free(doc);
        return SB_CFG_ERR_INVALID_STRUCTURE;
    }

    // 可运行的 sing-box 配置必须包含至少一个 inbound 与至少一个 outbound
    yyjson_val *inbounds = yyjson_obj_get(root, "inbounds");
    if (!yyjson_is_arr(inbounds) || yyjson_arr_size(inbounds) == 0) {
        append_error_message(err_out, "config must contain a non-empty \"inbounds\" array");
        yyjson_doc_free(doc);
        return SB_CFG_ERR_INVALID_STRUCTURE;
    }

    yyjson_val *outbounds = yyjson_obj_get(root, "outbounds");
    if (!yyjson_is_arr(outbounds) || yyjson_arr_size(outbounds) == 0) {
        append_error_message(err_out, "config must contain a non-empty \"outbounds\" array");
        yyjson_doc_free(doc);
        return SB_CFG_ERR_INVALID_STRUCTURE;
    }

    // 结构检查通过后立即释放文档树，再交由 sing-box 做深度校验
    yyjson_doc_free(doc);
    return sb_config_cli_check(buf, err_out);
}

/**
 * @brief 辅助函数：将可变 JSON 文档序列化为 2 空格缩进的标准 JSON 并安全写回 buf。
 *
 * 先完成序列化与容量扩展再覆盖原缓冲区，确保失败时不破坏原 buf 内容。
 *
 * @param mut_doc 待序列化的可变 JSON 文档。
 * @param buf     目标输出缓冲区。
 * @param err_out 可选错误信息输出缓冲区。
 * @return 写回状态码 SbConfigStatus。
 */
static SbConfigStatus write_mut_doc_to_buffer(const yyjson_mut_doc *mut_doc, Buffer *buf, Buffer *err_out) {
    size_t out_len = 0;
    yyjson_write_err write_err = {0};
    char *json_str = yyjson_mut_write_opts(mut_doc, YYJSON_WRITE_PRETTY_TWO_SPACES, nullptr, &out_len, &write_err);
    if (json_str == nullptr) {
        char msg_buf[256];
        const char *detail = (write_err.msg != nullptr) ? write_err.msg : "unknown write error";
        const int written = snprintf(msg_buf, sizeof(msg_buf), "failed to serialize json: %s", detail);
        if (written > 0) {
            append_error_message(err_out, msg_buf);
        }
        return SB_CFG_ERR_OUT_OF_MEMORY;
    }

    // 校验输出长度上限并提前扩容，保证失败时原 buf 数据不受影响
    if (out_len > BUFFER_MAX_CAPACITY) {
        free(json_str);
        append_error_message(err_out, "serialized json exceeds BUFFER_MAX_CAPACITY");
        return SB_CFG_ERR_BUFFER;
    }

    const BufferStatus ext_status = buffer_extend(buf, out_len);
    if (ext_status != BUF_OK) {
        free(json_str);
        append_error_message(err_out, "failed to extend target buffer for serialized json");
        return (ext_status == BUF_ERR_OUT_OF_MEMORY) ? SB_CFG_ERR_OUT_OF_MEMORY : SB_CFG_ERR_BUFFER;
    }

    if (out_len > 0) {
        memcpy(buf->data, json_str, out_len);
    }
    buf->size = out_len;
    free(json_str);
    return SB_CFG_OK;
}

bool inbound_type_from_str(const char *str, InboundType *out) {
    if (str == nullptr || out == nullptr) {
        return false;
    }
    if (strcmp(str, "mixed") == 0) {
        *out = INBOUND_MIXED;
        return true;
    }
    if (strcmp(str, "http") == 0) {
        *out = INBOUND_HTTP;
        return true;
    }
    if (strcmp(str, "socks") == 0) {
        *out = INBOUND_SOCKS;
        return true;
    }
    return false;
}

const char *inbound_type_to_str(const InboundType type) {
    switch (type) {
        case INBOUND_MIXED:
            return "mixed";
        case INBOUND_HTTP:
            return "http";
        case INBOUND_SOCKS:
            return "socks";
        default:
            return nullptr;
    }
}

SbConfigStatus sb_config_add_system_inbound(Buffer *buf, const InboundType type, const uint16_t port, Buffer *err_out) {
    const char *type_str = inbound_type_to_str(type);
    if (type_str == nullptr) {
        append_error_message(err_out, "invalid argument: unknown inbound type");
        return SB_CFG_ERR_INVALID_ARG;
    }

    if (port == 0) {
        append_error_message(err_out, "invalid argument: port must be between 1 and 65535");
        return SB_CFG_ERR_INVALID_ARG;
    }

    yyjson_doc *doc = nullptr;
    const SbConfigStatus parse_status = parse_json_doc(buf, &doc, err_out);
    if (parse_status != SB_CFG_OK) {
        return parse_status;
    }

    if (!yyjson_is_obj(yyjson_doc_get_root(doc))) {
        append_error_message(err_out, "config root must be a json object");
        yyjson_doc_free(doc);
        return SB_CFG_ERR_INVALID_STRUCTURE;
    }

    yyjson_mut_doc *mut_doc = yyjson_doc_mut_copy(doc, nullptr);
    yyjson_doc_free(doc);
    if (mut_doc == nullptr) {
        append_error_message(err_out, "failed to create mutable json document");
        return SB_CFG_ERR_OUT_OF_MEMORY;
    }

    yyjson_mut_val *root = yyjson_mut_doc_get_root(mut_doc);
    yyjson_mut_val *inbounds = yyjson_mut_obj_get(root, "inbounds");
    if (inbounds == nullptr) {
        // 原配置不含 inbounds 键时自动创建空数组
        inbounds = yyjson_mut_arr(mut_doc);
        yyjson_mut_val *key = yyjson_mut_str(mut_doc, "inbounds");
        if (inbounds == nullptr || key == nullptr || !yyjson_mut_obj_put(root, key, inbounds)) {
            append_error_message(err_out, "failed to create inbounds array");
            yyjson_mut_doc_free(mut_doc);
            return SB_CFG_ERR_OUT_OF_MEMORY;
        }
    } else if (!yyjson_mut_is_arr(inbounds)) {
        append_error_message(err_out, "\"inbounds\" field must be a json array");
        yyjson_mut_doc_free(mut_doc);
        return SB_CFG_ERR_INVALID_STRUCTURE;
    }

    yyjson_mut_val *inbound_obj = yyjson_mut_obj(mut_doc);
    if (inbound_obj == nullptr
        || !yyjson_mut_obj_add_str(mut_doc, inbound_obj, "type", type_str)
        || !yyjson_mut_obj_add_str(mut_doc, inbound_obj, "listen", "127.0.0.1")
        || !yyjson_mut_obj_add_uint(mut_doc, inbound_obj, "listen_port", port)
        || !yyjson_mut_arr_append(inbounds, inbound_obj)) {
        append_error_message(err_out, "failed to construct system inbound object");
        yyjson_mut_doc_free(mut_doc);
        return SB_CFG_ERR_OUT_OF_MEMORY;
    }

    const SbConfigStatus write_status = write_mut_doc_to_buffer(mut_doc, buf, err_out);
    yyjson_mut_doc_free(mut_doc);
    return write_status;
}

SbConfigStatus sb_config_remove_all_inbounds(Buffer *buf, Buffer *err_out) {
    yyjson_doc *doc = nullptr;
    const SbConfigStatus parse_status = parse_json_doc(buf, &doc, err_out);
    if (parse_status != SB_CFG_OK) {
        return parse_status;
    }

    if (!yyjson_is_obj(yyjson_doc_get_root(doc))) {
        append_error_message(err_out, "config root must be a json object");
        yyjson_doc_free(doc);
        return SB_CFG_ERR_INVALID_STRUCTURE;
    }

    // 复制为可变文档后即可释放只读文档
    yyjson_mut_doc *mut_doc = yyjson_doc_mut_copy(doc, nullptr);
    yyjson_doc_free(doc);
    if (mut_doc == nullptr) {
        append_error_message(err_out, "failed to create mutable json document");
        return SB_CFG_ERR_OUT_OF_MEMORY;
    }

    yyjson_mut_val *root = yyjson_mut_doc_get_root(mut_doc);
    yyjson_mut_val *key = yyjson_mut_str(mut_doc, "inbounds");
    yyjson_mut_val *empty_arr = yyjson_mut_arr(mut_doc);
    // yyjson_mut_obj_put 在键已存在时覆盖原值，不存在时自动新增该键
    if (key == nullptr || empty_arr == nullptr || !yyjson_mut_obj_put(root, key, empty_arr)) {
        append_error_message(err_out, "failed to set empty inbounds array");
        yyjson_mut_doc_free(mut_doc);
        return SB_CFG_ERR_OUT_OF_MEMORY;
    }

    const SbConfigStatus write_status = write_mut_doc_to_buffer(mut_doc, buf, err_out);
    yyjson_mut_doc_free(mut_doc);
    return write_status;
}
