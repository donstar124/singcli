cmake_minimum_required(VERSION 4.4)
project(singcli C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(CURL REQUIRED)

add_executable(singcli src/main.c
        src/filesystem/path_util.c
        src/fetcher.c
        src/vendor/yyjson.c
        src/config/sb_config.c
        src/mem.c
        src/config/config.c
        src/filesystem/file_util.c)
target_include_directories(singcli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(singcli PRIVATE CURL::libcurl)

# 启用 CTest 单元测试
enable_testing()

# mem 模块测试：动态缓冲区 Buffer 的创建、销毁、扩容、追加、插入、切片与收缩
add_executable(test_mem test/test_mem.c src/mem.c)
target_include_directories(test_mem PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_test(NAME test_mem COMMAND test_mem)

# path_util 模块测试：基于 XDG_CONFIG_HOME / HOME 的 sing-box 配置文件路径解析与边界检查
add_executable(test_path_util test/test_path_util.c src/filesystem/path_util.c)
target_include_directories(test_path_util PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_test(NAME test_path_util COMMAND test_path_util)

# fetcher 模块测试：本地配置文件读取与 libcurl 远程拉取写入缓冲区（含溢出与错误处理）
add_executable(test_fetcher test/test_fetcher.c src/fetcher.c src/mem.c)
target_include_directories(test_fetcher PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(test_fetcher PRIVATE CURL::libcurl)
add_test(NAME test_fetcher COMMAND test_fetcher)

# sb_config 模块测试：JSON/JSONC 语法校验、sing-box 子进程管道校验、完整结构检查与入站修改
add_executable(test_sb_config test/test_sb_config.c src/config/sb_config.c src/vendor/yyjson.c src/mem.c)
target_include_directories(test_sb_config PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_test(NAME test_sb_config COMMAND test_sb_config)

# file_util 模块测试：缓冲区覆盖写入与追加写入已存在普通文件
add_executable(test_file_util test/test_file_util.c src/filesystem/file_util.c src/mem.c)
target_include_directories(test_file_util PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_test(NAME test_file_util COMMAND test_file_util)

# config 模块测试：singcli.json 配置结构初始化、序列化与反序列化校验
add_executable(test_config test/test_config.c src/config/config.c src/vendor/yyjson.c src/mem.c)
target_include_directories(test_config PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_test(NAME test_config COMMAND test_config)