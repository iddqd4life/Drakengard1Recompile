cmake_minimum_required(VERSION 3.20)
project(native_game_task_identity_tests LANGUAGES CXX)

add_executable(native_game_task_identity_tests test_registry.cpp)
target_compile_features(native_game_task_identity_tests PRIVATE cxx_std_20)
target_include_directories(native_game_task_identity_tests PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../runner")

enable_testing()
add_test(NAME native_game_task_identity_tests COMMAND native_game_task_identity_tests)
