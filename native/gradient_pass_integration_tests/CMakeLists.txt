cmake_minimum_required(VERSION 3.20)
project(native_gradient_pass_integration_tests LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The native gradient pass integration test requires Windows/WGL")
endif()

enable_testing()
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../field_gradient_gpu"
                 "${CMAKE_CURRENT_BINARY_DIR}/field_gradient_gpu")

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
add_executable(native_gradient_pass_integration_tests
    integration_tests.cpp
    "${REPO_ROOT}/native/gradient_engine_bridge/engine_state_extraction.cpp")
target_compile_features(native_gradient_pass_integration_tests PRIVATE cxx_std_20)
target_include_directories(native_gradient_pass_integration_tests PRIVATE
    "${REPO_ROOT}/native"
    "${REPO_ROOT}/native/runner")
target_compile_definitions(native_gradient_pass_integration_tests PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(native_gradient_pass_integration_tests PRIVATE
    field_gradient_gpu opengl32 user32 gdi32)
if(MINGW)
    target_link_options(native_gradient_pass_integration_tests PRIVATE -static)
endif()

add_test(NAME native_gradient_pass_integration_tests
         COMMAND native_gradient_pass_integration_tests)
set_tests_properties(native_gradient_pass_integration_tests PROPERTIES SKIP_RETURN_CODE 77)
