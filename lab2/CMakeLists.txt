cmake_minimum_required(VERSION 4.3)
project(OC C)

set(CMAKE_C_STANDARD 11)
find_package(Threads REQUIRED)
target_link_libraries(OC PRIVATE Threads::Threads)

add_executable(OC
        main.c
)
