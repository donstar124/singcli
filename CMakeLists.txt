cmake_minimum_required(VERSION 4.4)
project(demo C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(CURL REQUIRED)

add_executable(demo src/main.c
        src/path_util.c
        src/fetcher.c
        src/yyjson.c
        src/json_util.c
        src/mem.c)
target_include_directories(demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(demo PRIVATE CURL::libcurl)