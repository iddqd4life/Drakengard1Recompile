cmake_minimum_required(VERSION 3.20)
project(gradient_engine_state_extraction LANGUAGES CXX)

enable_testing()

add_library(engine_gradient_extraction STATIC engine_state_extraction.cpp)
target_compile_features(engine_gradient_extraction PUBLIC cxx_std_20)
target_include_directories(engine_gradient_extraction PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_executable(engine_state_extraction_tests engine_state_extraction_tests.cpp)
target_compile_features(engine_state_extraction_tests PRIVATE cxx_std_20)
target_link_libraries(engine_state_extraction_tests PRIVATE engine_gradient_extraction)
add_test(NAME engine_state_extraction_success
         COMMAND engine_state_extraction_tests success)
add_test(NAME engine_state_extraction_identity_gate
         COMMAND engine_state_extraction_tests identity-gate)
add_test(NAME engine_state_extraction_bounds
         COMMAND engine_state_extraction_tests bounds)

if(MINGW)
    target_link_options(engine_gradient_extraction INTERFACE -static)
endif()

# Extraction is CPU-only and remains buildable without a graphics backend.
if(NOT WIN32)
    message(STATUS "Standalone field-gradient WGL tests omitted; CPU extraction remains enabled")
    return()
endif()

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../field_gradient_gpu"
                 "${CMAKE_CURRENT_BINARY_DIR}/field_gradient_gpu")

add_executable(engine_extract_gpu_tests engine_extract_gpu_tests.cpp)
target_compile_features(engine_extract_gpu_tests PRIVATE cxx_std_20)
target_compile_definitions(engine_extract_gpu_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(engine_extract_gpu_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../field_gradient_gpu")
target_link_libraries(engine_extract_gpu_tests PRIVATE
    engine_gradient_extraction field_gradient_gpu opengl32 user32 gdi32)
add_test(NAME engine_extract_gpu_framebuffer COMMAND engine_extract_gpu_tests)
set_tests_properties(engine_extract_gpu_framebuffer PROPERTIES SKIP_RETURN_CODE 77)
add_test(NAME engine_extract_gpu_wgl_proc_sentinels
         COMMAND engine_extract_gpu_tests --test-wgl-proc-sentinels)
