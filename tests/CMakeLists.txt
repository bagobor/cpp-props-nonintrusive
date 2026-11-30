add_executable(props-tests tests.cpp other_tu.cpp)
target_link_libraries(props-tests PRIVATE props::props)
props_set_warnings(props-tests)
add_test(NAME props-tests COMMAND props-tests)
