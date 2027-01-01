cmake_minimum_required(VERSION 3.21)
project(NativeModel LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "native_model currently reuses the runner's WGL context and requires Windows")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
add_executable(native_model native_model.cpp)
target_include_directories(native_model PRIVATE "${REPO_ROOT}/native/runner")
target_link_libraries(native_model PRIVATE opengl32 gdi32 user32)

enable_testing()
add_test(NAME native_model_synthetic_render COMMAND native_model --self-test)
set_tests_properties(native_model_synthetic_render PROPERTIES TIMEOUT 30)
