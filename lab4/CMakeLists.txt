cmake_minimum_required(VERSION 3.16)
project(OSLab4 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(impl1 SHARED impl1.c)
add_library(impl2 SHARED impl2.c)

add_executable(program1 program1.c)
target_link_libraries(program1 PRIVATE impl1)

add_executable(program2 program2.c)
target_link_libraries(program2 PRIVATE ${CMAKE_DL_LIBS})

add_dependencies(program2 impl1 impl2)

if(UNIX AND NOT APPLE)
    target_link_libraries(impl1 PRIVATE m)
    target_link_libraries(impl2 PRIVATE m)
endif()