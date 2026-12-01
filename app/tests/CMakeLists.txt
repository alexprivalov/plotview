find_package(Qt6 REQUIRED COMPONENTS Test)

function(pv_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARGN})
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/app)
    target_compile_options(${name} PRIVATE ${PV_WARNINGS})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endfunction()

pv_test(tst_bridge plotview_bridge)
pv_test(tst_viewtransform Qt6::Gui)
pv_test(tst_plotview plotview_ui)
pv_test(tst_mainwindow plotview_ui)

# Benchmarks: not run by ctest.
qt_add_executable(bench_plotview bench_plotview.cpp)
target_link_libraries(bench_plotview PRIVATE Qt6::Test plotview_ui)
target_compile_definitions(bench_plotview PRIVATE PV_SAMPLES_DIR="${PROJECT_SOURCE_DIR}/samples")
target_compile_options(bench_plotview PRIVATE ${PV_WARNINGS})
