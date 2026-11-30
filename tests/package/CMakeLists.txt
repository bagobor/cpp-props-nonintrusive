# Not part of the main build. Checks that an installed props is usable:
#
#   cmake --install build/dev --prefix <prefix>
#   cmake -S tests/package -B build/package -DCMAKE_PREFIX_PATH=<prefix>
#   cmake --build build/package
cmake_minimum_required(VERSION 3.14)
project(props-package-check LANGUAGES CXX)

find_package(props 0.1 REQUIRED)

add_executable(props-package-check main.cpp)
target_link_libraries(props-package-check PRIVATE props::props)
