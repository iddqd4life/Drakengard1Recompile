cmake_minimum_required(VERSION 3.20)
project(native_game_task_overlay_fixture LANGUAGES CXX)

if(NOT DOD1_REPO_ROOT OR NOT PS2RECOMP_ROOT)
    message(FATAL_ERROR "DOD1_REPO_ROOT and PS2RECOMP_ROOT are required")
endif()

add_library(ps2_runtime STATIC stub.cpp)
target_compile_features(ps2_runtime PRIVATE cxx_std_20)
target_include_directories(ps2_runtime PRIVATE
    "${PS2RECOMP_ROOT}/ps2xRuntime/include"
    "${PS2RECOMP_ROOT}/ps2xRuntime/src/lib"
    "${PS2RECOMP_ROOT}/ps2xIOP/include"
    "${DOD1_REPO_ROOT}/native/runner")

set(DRAKENGARD_PS2RECOMP_ROOT "${PS2RECOMP_ROOT}")
include("${DOD1_REPO_ROOT}/native/runner/cmake/scheduler.cmake")
