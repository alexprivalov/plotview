find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(plotview WIN32 main.cpp)
target_link_libraries(plotview PRIVATE Qt6::Widgets plotview_bridge)
target_compile_options(plotview PRIVATE ${PV_WARNINGS})
add_subdirectory(tests)
