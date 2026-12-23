cmake_minimum_required(VERSION 3.16)
project(JobDAGS C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew/opt/cjson")

find_package(cJSON CONFIG REQUIRED)

add_executable(scheduler
        main.c
        config.c
        graph.c
        scheduler.c
)

target_link_libraries(scheduler PRIVATE cjson)
target_include_directories(scheduler PRIVATE /opt/homebrew/opt/cjson/include)

target_compile_options(scheduler PRIVATE -Wall -Wextra)
