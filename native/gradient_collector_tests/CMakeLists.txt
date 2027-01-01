cmake_minimum_required(VERSION 3.20)
project(native_gradient_collector_tests LANGUAGES CXX)

enable_testing()

add_executable(native_gradient_collector_tests collector_tests.cpp)
target_compile_features(native_gradient_collector_tests PRIVATE cxx_std_20)
target_include_directories(native_gradient_collector_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../runner")
if(MINGW)
    target_link_options(native_gradient_collector_tests PRIVATE -static)
endif()
add_test(NAME native_gradient_collector_tests COMMAND native_gradient_collector_tests)
