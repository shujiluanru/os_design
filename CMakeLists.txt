cmake_minimum_required(VERSION 3.16)
project(memory_manager VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include(CTest)
option(BUILD_GUI "Build the Qt Widgets desktop simulator" ON)

add_subdirectory(physical)
add_subdirectory(virtual)
if(BUILD_GUI)
    add_subdirectory(app)
endif()
