find_package(Qt6 REQUIRED COMPONENTS Concurrent Widgets)
qt_standard_project_setup()

qt_add_library(plotview_ui STATIC MainWindow.cpp MainWindow.h PlotView.cpp PlotView.h ViewTransform.h)
target_link_libraries(plotview_ui PUBLIC Qt6::Widgets plotview_bridge PRIVATE Qt6::Concurrent)
target_include_directories(plotview_ui PUBLIC .)
target_compile_options(plotview_ui PRIVATE ${PV_WARNINGS})

qt_add_executable(plotview WIN32 main.cpp)
target_link_libraries(plotview PRIVATE plotview_ui)
target_compile_options(plotview PRIVATE ${PV_WARNINGS})

add_subdirectory(tests)
