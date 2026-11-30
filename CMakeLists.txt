cmake_minimum_required(VERSION 3.14)
project(cpp-props LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(cpp-props main.cpp props.h)

enable_testing()
add_executable(props-tests tests/tests.cpp tests/other_tu.cpp props.h)
add_test(NAME props-tests COMMAND props-tests)
add_test(NAME demo COMMAND cpp-props)
