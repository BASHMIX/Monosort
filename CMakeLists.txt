cmake_minimum_required(VERSION 3.20)
project(Monosort LANGUAGES CXX RC)

# --- Standard / toolchain -----------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT MSVC)
    message(WARNING "Monosort targets the MSVC toolchain; other compilers are untested.")
endif()

# --- Dependencies -------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
)
FetchContent_MakeAvailable(nlohmann_json)

# --- Target -------------------------------------------------------------------
add_executable(monosort
    src/main.cpp
    src/cli/CommandLineParser.cpp
    src/shell/DesktopView.cpp
    src/shell/DesktopEnumerator.cpp
    src/monitor/MonitorManager.cpp
    src/sort/IconSorter.cpp
    src/layout/LayoutStore.cpp
    src/registry/MenuInstaller.cpp
    src/registry/Elevation.cpp
    # CMake feeds .manifest sources to the MSVC manifest tool (PerMonitorV2
    # DPI awareness, asInvoker), merged with the default app manifest.
    app.manifest
    # Embeds the application icon (monosort.ico).
    monosort.rc
)

target_include_directories(monosort PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(monosort PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(monosort PRIVATE
    nlohmann_json::nlohmann_json
    Shell32
    Shlwapi
    Ole32
    OleAut32
    User32
    Gdi32
    Advapi32
)

if(MSVC)
    # /wd4090: the shell PIDL typedefs carry an __unaligned qualifier (a no-op on
    # x64) that we cannot match without STRICT_TYPED_ITEMIDS; the warning is noise.
    target_compile_options(monosort PRIVATE /W4 /permissive- /utf-8 /wd4090)
endif()
