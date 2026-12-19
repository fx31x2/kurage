cmake_minimum_required(VERSION 3.21)
project(Kurage VERSION 0.1.1 LANGUAGES CXX RC)

if(NOT MSVC)
    message(FATAL_ERROR "Kurage currently supports only MSVC on Windows.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link the C++ runtime statically so the app ships as a single exe.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(Kurage WIN32
    src/afterimage.cpp
    src/app.cpp
    src/app.manifest
    src/app.rc
    src/autostart.cpp
    src/click_target.cpp
    src/display.cpp
    src/jellyfish.cpp
    src/jellyfish_menu.cpp
    src/line_renderer.cpp
    src/main.cpp
    src/overlay.cpp
    src/settings.cpp
    src/settings_window.cpp
    src/shader.cpp
    src/tray_icon.cpp
    src/world.cpp
)

set_source_files_properties(src/app.rc PROPERTIES
    COMPILE_DEFINITIONS "KURAGE_VERSION_MAJOR=${PROJECT_VERSION_MAJOR};KURAGE_VERSION_MINOR=${PROJECT_VERSION_MINOR};KURAGE_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/app.ico"
)

target_compile_definitions(Kurage PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(Kurage PRIVATE /W4 /permissive- /utf-8)
target_link_libraries(Kurage PRIVATE d3d11 dxgi dcomp d3dcompiler dwmapi comctl32 advapi32)
