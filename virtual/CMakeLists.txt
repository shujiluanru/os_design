add_library(virtual_memory STATIC src/pager.cpp)
target_include_directories(virtual_memory PUBLIC include)

if(BUILD_TESTING)
    add_executable(virtual_tests tests/virtual_tests.cpp)
    target_link_libraries(virtual_tests PRIVATE virtual_memory)
    add_test(NAME virtual_tests COMMAND virtual_tests)
endif()
