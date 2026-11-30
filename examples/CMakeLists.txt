# One executable per example. Each also runs as a test so that the examples
# keep working.
function(props_add_example name)
  add_executable(props-example-${name} ${ARGN})
  target_link_libraries(props-example-${name} PRIVATE props::props)
  props_set_warnings(props-example-${name})
  if(PROPS_BUILD_TESTS)
    add_test(NAME example-${name} COMMAND props-example-${name})
  endif()
endfunction()

props_add_example(basic basic/main.cpp)
props_add_example(serialize serialize/main.cpp)
props_add_example(inheritance inheritance/main.cpp)
props_add_example(config config/main.cpp)
