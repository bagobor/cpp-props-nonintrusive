# Benchmarks are off by default: configure with -DPROPS_BUILD_BENCHMARKS=ON or
# use the "bench" preset. Google Benchmark, and EnTT for the comparison, are
# downloaded at configure time.
include(FetchContent)

option(PROPS_BENCHMARK_ENTT "Compare against entt::meta (downloads EnTT)" ON)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
FetchContent_Declare(googlebenchmark
  GIT_REPOSITORY https://github.com/google/benchmark.git
  GIT_TAG v1.9.1
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(googlebenchmark)

add_executable(props-benchmarks benchmarks.cpp)
target_link_libraries(props-benchmarks PRIVATE props::props benchmark::benchmark_main)
props_set_warnings(props-benchmarks)

if(PROPS_BENCHMARK_ENTT)
  FetchContent_Declare(entt
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG ${PROPS_ENTT_TAG}
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(entt)
  # EnTT is header-only. Its headers are added as system headers so that
  # this repo's warning flags do not report on them.
  target_include_directories(props-benchmarks SYSTEM PRIVATE ${entt_SOURCE_DIR}/src)
  target_compile_definitions(props-benchmarks PRIVATE PROPS_BENCHMARK_ENTT=1)
endif()
