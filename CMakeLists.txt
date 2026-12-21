cmake_minimum_required(VERSION 4.4)
project(demo C)

set(CMAKE_C_STANDARD 11)

add_executable(demo src/main.c)
target_include_directories(demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)