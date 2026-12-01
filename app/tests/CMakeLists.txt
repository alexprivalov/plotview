find_package(Qt6 REQUIRED COMPONENTS Test)

qt_add_executable(tst_bridge tst_bridge.cpp)
target_link_libraries(tst_bridge PRIVATE Qt6::Test plotview_bridge)
target_compile_options(tst_bridge PRIVATE ${PV_WARNINGS})
add_test(NAME bridge COMMAND tst_bridge)
