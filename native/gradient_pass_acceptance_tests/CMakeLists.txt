cmake_minimum_required(VERSION 3.20)
project(native_gradient_pass_acceptance_tests LANGUAGES CXX)

enable_testing()
add_executable(native_gradient_pass_acceptance_tests main.cpp)
target_compile_features(native_gradient_pass_acceptance_tests PRIVATE cxx_std_20)
target_include_directories(native_gradient_pass_acceptance_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../runner"
    "${CMAKE_CURRENT_SOURCE_DIR}/../field_gradient_gpu"
    "${CMAKE_CURRENT_SOURCE_DIR}/../render_commands"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
if(MINGW)
    target_link_options(native_gradient_pass_acceptance_tests PRIVATE -static)
endif()
add_test(NAME native_gradient_pass_acceptance_tests
    COMMAND native_gradient_pass_acceptance_tests)
