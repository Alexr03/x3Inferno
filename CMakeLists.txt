cmake_minimum_required(VERSION 3.24)
project(x3inferno VERSION 0.1.0 LANGUAGES CXX)

add_library(x3inferno SHARED src/x3inferno.cpp src/menu.cpp)
target_include_directories(x3inferno PRIVATE vendor)
target_compile_features(x3inferno PRIVATE cxx_std_20)
target_compile_options(x3inferno PRIVATE /W4 /permissive- /utf-8)
target_compile_definitions(x3inferno PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE X3INFERNO_VERSION="${PROJECT_VERSION}")
target_link_libraries(x3inferno PRIVATE psapi user32 gdi32)
# Static runtime: the DLL is dropped into the mods folder on its own.
set_target_properties(x3inferno PROPERTIES PREFIX "" OUTPUT_NAME "x3Inferno" SUFFIX ".dll"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
