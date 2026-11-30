cmake_minimum_required(VERSION 3.14)
project(props VERSION 0.1.0 LANGUAGES CXX)

# Tests, examples and install rules are on only when this is the project
# being built, not when it is pulled in with add_subdirectory or FetchContent.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(PROPS_IS_TOP_LEVEL ON)
else()
  set(PROPS_IS_TOP_LEVEL OFF)
endif()

option(PROPS_BUILD_TESTS "Build the props tests" ${PROPS_IS_TOP_LEVEL})
option(PROPS_BUILD_EXAMPLES "Build the props examples" ${PROPS_IS_TOP_LEVEL})
option(PROPS_EXAMPLE_ENTT "Also build the EnTT example (downloads EnTT)" OFF)
option(PROPS_EXAMPLE_IMGUI "Also build the ImGui property editor example (downloads Dear ImGui and GLFW, needs OpenGL)" OFF)
option(PROPS_BUILD_BENCHMARKS "Build the props benchmarks (downloads Google Benchmark)" OFF)
option(PROPS_INSTALL "Generate install rules for props" ${PROPS_IS_TOP_LEVEL})

# Version of EnTT used by the EnTT example and by the benchmarks.
set(PROPS_ENTT_TAG v3.14.0)

include(GNUInstallDirs)

add_library(props INTERFACE)
add_library(props::props ALIAS props)
target_include_directories(props INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(props INTERFACE cxx_std_17)

# Warning flags for this repo's own tests and examples; never applied to users.
function(props_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
endfunction()

if(PROPS_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(PROPS_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(PROPS_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()

if(PROPS_INSTALL)
  include(CMakePackageConfigHelpers)
  set(PROPS_CMAKE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/props)

  install(TARGETS props EXPORT propsTargets)
  install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  install(EXPORT propsTargets NAMESPACE props:: DESTINATION ${PROPS_CMAKE_DIR})

  configure_package_config_file(cmake/propsConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/propsConfig.cmake
    INSTALL_DESTINATION ${PROPS_CMAKE_DIR})
  write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/propsConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMinorVersion
    ARCH_INDEPENDENT)
  install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/propsConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/propsConfigVersion.cmake
    DESTINATION ${PROPS_CMAKE_DIR})
endif()
