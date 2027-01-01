cmake_minimum_required(VERSION 3.20)
project(native_hud_scene_gpu LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "native_hud_scene_gpu requires Windows/WGL")
endif()

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
add_executable(native_hud_scene_gpu_test
    "${REPO_ROOT}/tests/test_native_hud_scene_gpu.cpp"
)
target_compile_features(native_hud_scene_gpu_test PRIVATE cxx_std_20)
target_include_directories(native_hud_scene_gpu_test PRIVATE
    "${REPO_ROOT}/tests"
    "${REPO_ROOT}/native/runner"
)
target_compile_definitions(native_hud_scene_gpu_test PRIVATE
    UNICODE
    _UNICODE
)
target_link_libraries(native_hud_scene_gpu_test PRIVATE opengl32 user32 gdi32)

if(MSVC)
    target_compile_options(native_hud_scene_gpu_test PRIVATE /UNDEBUG)
    set_property(TARGET native_hud_scene_gpu_test PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_compile_options(native_hud_scene_gpu_test PRIVATE -UNDEBUG)
endif()
if(MINGW)
    target_link_options(native_hud_scene_gpu_test PRIVATE -static)
endif()

enable_testing()
add_test(NAME native_hud_scene_gpu_exact_corners COMMAND native_hud_scene_gpu_test)
add_test(NAME native_hud_scene_gpu_pause_markers_flag_off
    COMMAND native_hud_scene_gpu_test --pause-marker-env-off)
