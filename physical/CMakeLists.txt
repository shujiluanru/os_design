add_library(physical_memory STATIC src/physical_memory.cpp)
target_include_directories(physical_memory PUBLIC include)

if(BUILD_TESTING)
    add_executable(physical_tests tests/physical_tests.cpp)
    target_link_libraries(physical_tests PRIVATE physical_memory)
    add_test(NAME physical_tests COMMAND physical_tests)
endif()
