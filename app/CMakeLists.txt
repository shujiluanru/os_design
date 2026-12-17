find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

add_library(memory_panels STATIC
    physical_panel.cpp
    virtual_panel.cpp
)
target_include_directories(memory_panels PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(memory_panels PUBLIC
    Qt${QT_VERSION_MAJOR}::Widgets
    physical_memory
    virtual_memory
)

add_executable(memory_manager main.cpp)
target_link_libraries(memory_manager PRIVATE memory_panels)

if(BUILD_TESTING)
    add_executable(gui_tests tests/gui_tests.cpp)
    target_link_libraries(gui_tests PRIVATE memory_panels)
    add_test(NAME gui_tests COMMAND gui_tests)
    set_tests_properties(gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 10)
endif()
