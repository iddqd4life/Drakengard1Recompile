cmake_minimum_required(VERSION 3.20)
project(field_gradient_gpu_probe LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The standalone GPU probe currently requires Windows/WGL")
endif()

enable_testing()
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../render_commands"
                 "${CMAKE_CURRENT_BINARY_DIR}/render_commands")

add_library(field_gradient_gpu STATIC field_gradient_gpu.cpp)
target_include_directories(field_gradient_gpu PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(field_gradient_gpu PUBLIC cxx_std_20)
target_compile_definitions(field_gradient_gpu PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(field_gradient_gpu PUBLIC render_commands_contract)

add_executable(field_gradient_gpu_probe main.cpp)
target_compile_features(field_gradient_gpu_probe PRIVATE cxx_std_20)
target_compile_definitions(field_gradient_gpu_probe PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(field_gradient_gpu_probe PRIVATE field_gradient_gpu opengl32 user32 gdi32)
# llvm-mingw otherwise imports libc++.dll and libunwind.dll at runtime. Keep
# the probe runnable from a normal shell without copying toolchain DLLs around.
if(MINGW)
    target_link_options(field_gradient_gpu INTERFACE -static)
endif()

add_test(NAME field_gradient_gpu_framebuffer COMMAND field_gradient_gpu_probe)
set_tests_properties(field_gradient_gpu_framebuffer PROPERTIES SKIP_RETURN_CODE 77)
