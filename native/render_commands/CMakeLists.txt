cmake_minimum_required(VERSION 3.20)
project(render_commands_contract LANGUAGES CXX)

add_library(render_commands_contract INTERFACE)
target_include_directories(render_commands_contract INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(render_commands_contract INTERFACE cxx_std_20)

enable_testing()
add_executable(gradient_command_contract_tests gradient_command_contract_tests.cpp)
target_link_libraries(gradient_command_contract_tests PRIVATE render_commands_contract)
if(MINGW)
    target_link_options(gradient_command_contract_tests PRIVATE -static)
endif()
add_test(NAME gradient_command_contract_tests COMMAND gradient_command_contract_tests)
