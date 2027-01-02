cmake_minimum_required(VERSION 4.4)
project(singcli C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(CURL REQUIRED)

# 第三方库：单独构建为静态库，避免多目标重复编译
add_library(yyjson STATIC src/vendor/yyjson.c)
target_include_directories(yyjson PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# 核心业务静态库：聚合所有底层与业务模块
add_library(singcli_core STATIC
        src/mem.c
        src/fetcher.c
        src/filesystem/path_util.c
        src/filesystem/file_util.c
        src/config/config.c
        src/config/sb_config.c)
target_include_directories(singcli_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(singcli_core PUBLIC CURL::libcurl PRIVATE yyjson)

# 命令行主程序
add_executable(singcli
        src/main.c
        src/cli/cli_internal.c
        src/cli/help.c
        src/cli/init.c
        src/cli/pull.c)
target_link_libraries(singcli PRIVATE singcli_core)

# 启用 CTest 单元测试
enable_testing()

function(add_singcli_test name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE singcli_core)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# mem 模块测试：动态缓冲区 Buffer 的创建、销毁、扩容、追加、插入、切片与收缩
add_singcli_test(test_mem test/test_mem.c)

# path_util 模块测试：基于 XDG 规范的路径解析与文件/父目录创建
add_singcli_test(test_path_util test/test_path_util.c)

# fetcher 模块测试：本地与远程订阅配置拉取写入缓冲区（含溢出与错误处理）
add_singcli_test(test_fetcher test/test_fetcher.c)

# sb_config 模块测试：JSON/JSONC 语法校验、sing-box 子进程管道校验、完整结构检查与入站修改
add_singcli_test(test_sb_config test/test_sb_config.c)

# file_util 模块测试：缓冲区覆盖写入与追加写入已存在普通文件
add_singcli_test(test_file_util test/test_file_util.c)

# config 模块测试：singcli.json 配置结构初始化、序列化与反序列化校验
add_singcli_test(test_config test/test_config.c)
