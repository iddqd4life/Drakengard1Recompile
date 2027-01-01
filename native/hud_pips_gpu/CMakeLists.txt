cmake_minimum_required(VERSION 3.20)
project(native_hud_pips_gpu LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "native_hud_pips_gpu requires Windows/WGL")
endif()

add_executable(native_hud_pips_gpu_test
    main.cpp
    hud_pips_gpu.cpp
)
target_compile_features(native_hud_pips_gpu_test PRIVATE cxx_std_20)
target_compile_definitions(native_hud_pips_gpu_test PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
)
target_link_libraries(native_hud_pips_gpu_test PRIVATE opengl32 user32 gdi32)

if(MSVC)
    # Keep the standalone probe independent of a separately installed MSVC
    # redistributable. Windows' OpenGL ICD remains a system/driver dependency.
    set_property(TARGET native_hud_pips_gpu_test PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
if(MINGW)
    # Match the local llvm-mingw probes: avoid importing libc++.dll,
    # libunwind.dll, or the MinGW runtime DLLs at standalone launch.
    target_link_options(native_hud_pips_gpu_test PRIVATE -static)
endif()

enable_testing()
add_test(NAME native_hud_pips_gpu_framebuffer COMMAND native_hud_pips_gpu_test)
set_tests_properties(native_hud_pips_gpu_framebuffer PROPERTIES SKIP_RETURN_CODE 77)
