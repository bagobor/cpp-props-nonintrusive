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

# Examples that need other libraries. Off by default; the "extras" preset
# turns both on. The libraries are downloaded at configure time.
if(PROPS_EXAMPLE_ENTT OR PROPS_EXAMPLE_IMGUI)
  include(FetchContent)
endif()

if(PROPS_EXAMPLE_ENTT)
  FetchContent_Declare(entt
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG ${PROPS_ENTT_TAG}
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(entt)

  props_add_example(entt entt/main.cpp)
  # System headers, so that this repo's warning flags do not report on EnTT.
  target_include_directories(props-example-entt SYSTEM PRIVATE ${entt_SOURCE_DIR}/src)
endif()

if(PROPS_EXAMPLE_IMGUI)
  find_package(OpenGL REQUIRED)

  set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
  set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(glfw)

  # Dear ImGui has no CMake build of its own: compile the files it needs.
  FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(imgui)
  add_library(props-example-imgui-lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
  target_include_directories(props-example-imgui-lib SYSTEM PUBLIC ${imgui_SOURCE_DIR})
  target_compile_features(props-example-imgui-lib PUBLIC cxx_std_17)
  target_compile_definitions(props-example-imgui-lib PRIVATE GL_SILENCE_DEPRECATION)
  target_link_libraries(props-example-imgui-lib PUBLIC glfw OpenGL::GL)

  add_executable(props-example-imgui_editor imgui_editor/main.cpp imgui_editor/property_editor.h)
  target_link_libraries(props-example-imgui_editor PRIVATE props::props props-example-imgui-lib)
  target_compile_definitions(props-example-imgui_editor PRIVATE GL_SILENCE_DEPRECATION)
  props_set_warnings(props-example-imgui_editor)
  if(PROPS_BUILD_TESTS)
    # Without a window, so that it runs on machines with no display.
    add_test(NAME example-imgui_editor COMMAND props-example-imgui_editor --headless)
  endif()
endif()
