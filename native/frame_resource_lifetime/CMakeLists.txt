cmake_minimum_required(VERSION 3.20)
project(frame_resource_lifetime_model LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The isolated OpenGL integration test currently requires Windows/WGL")
endif()

enable_testing()
find_package(Threads REQUIRED)

add_executable(frame_resource_lifetime_tests tests.cpp)
target_compile_features(frame_resource_lifetime_tests PRIVATE cxx_std_20)
target_include_directories(frame_resource_lifetime_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(frame_resource_lifetime_tests PRIVATE Threads::Threads)
target_compile_definitions(frame_resource_lifetime_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
    target_compile_options(frame_resource_lifetime_tests PRIVATE /W4 /WX)
else()
    target_compile_options(frame_resource_lifetime_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME frame_resource_lifetime_model COMMAND frame_resource_lifetime_tests)

add_executable(frame_resource_lifetime_opengl_fence_test gpu_integration_test.cpp)
target_compile_features(frame_resource_lifetime_opengl_fence_test PRIVATE cxx_std_20)
target_compile_definitions(frame_resource_lifetime_opengl_fence_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(frame_resource_lifetime_opengl_fence_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(frame_resource_lifetime_opengl_fence_test PRIVATE opengl32 user32 gdi32)
if(MSVC)
    target_compile_options(frame_resource_lifetime_opengl_fence_test PRIVATE /W4 /WX)
else()
    target_compile_options(frame_resource_lifetime_opengl_fence_test PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_link_options(frame_resource_lifetime_opengl_fence_test PRIVATE -static)
endif()

add_test(NAME frame_resource_lifetime_real_opengl_fence
         COMMAND frame_resource_lifetime_opengl_fence_test)
set_tests_properties(frame_resource_lifetime_real_opengl_fence PROPERTIES SKIP_RETURN_CODE 77)

add_executable(frame_resource_lifetime_hud_ssbo_vertical_test
    hud_ssbo_vertical_test.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../hud_pips_gpu/hud_pips_gpu.cpp"
)
target_compile_features(frame_resource_lifetime_hud_ssbo_vertical_test PRIVATE cxx_std_20)
target_compile_definitions(frame_resource_lifetime_hud_ssbo_vertical_test PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_include_directories(frame_resource_lifetime_hud_ssbo_vertical_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../hud_pips_gpu")
target_link_libraries(frame_resource_lifetime_hud_ssbo_vertical_test PRIVATE
    opengl32 user32 gdi32)
if(MSVC)
    set_property(TARGET frame_resource_lifetime_hud_ssbo_vertical_test PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(frame_resource_lifetime_hud_ssbo_vertical_test PRIVATE /W4 /WX)
else()
    target_compile_options(frame_resource_lifetime_hud_ssbo_vertical_test PRIVATE
        -Wall -Wextra -Wpedantic -Werror)
    target_link_options(frame_resource_lifetime_hud_ssbo_vertical_test PRIVATE -static)
endif()
add_test(NAME frame_resource_lifetime_hud_ssbo_vertical
         COMMAND frame_resource_lifetime_hud_ssbo_vertical_test)
set_tests_properties(frame_resource_lifetime_hud_ssbo_vertical PROPERTIES SKIP_RETURN_CODE 77)
