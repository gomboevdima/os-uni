cmake_minimum_required(VERSION 3.16)
project(OC C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(parent parent.c)
add_executable(child child.c)
add_dependencies(parent child)

# Для POSIX-семафоров при сборке на Linux.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    target_link_libraries(parent PRIVATE Threads::Threads rt)
    target_link_libraries(child PRIVATE Threads::Threads rt)
endif()
