find_package(Qt6 REQUIRED COMPONENTS Test)

function(pv_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARGN})
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/app)
    target_compile_options(${name} PRIVATE ${PV_WARNINGS})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

pv_test(tst_bridge plotview_bridge)
pv_test(tst_viewtransform Qt6::Gui)
