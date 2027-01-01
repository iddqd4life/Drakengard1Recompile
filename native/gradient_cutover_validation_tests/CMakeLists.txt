cmake_minimum_required(VERSION 3.20)
project(gradient_cutover_validation_tests LANGUAGES CXX)

enable_testing()

add_executable(gradient_cutover_validation_tests validation_tests.cpp)
target_compile_features(gradient_cutover_validation_tests PRIVATE cxx_std_20)
target_include_directories(gradient_cutover_validation_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${CMAKE_CURRENT_SOURCE_DIR}/../runner")
add_test(NAME gradient_cutover_validation COMMAND gradient_cutover_validation_tests)
