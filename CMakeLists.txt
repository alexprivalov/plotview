cmake_minimum_required(VERSION 3.24)
# Must be set before project(); cargo gets the same value below so Rust objects match.
set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "")
set(CMAKE_BUILD_TYPE Release CACHE STRING "")  # before project(): MSVC defaults to Debug
project(plotview LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # for clangd
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Rust always links the release CRT (/MD), so all C++ uses it too.
# Debug on MSVC would mix it with Qt's debug CRT; use RelWithDebInfo instead.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>) # sources are UTF-8

# Warnings as errors for our own targets only (not Qt or cxx-generated code).
if(MSVC)
    set(PV_WARNINGS /W4 /WX)
else()
    set(PV_WARNINGS -Wall -Wextra -Werror)
endif()

include(FetchContent)
FetchContent_Declare(Corrosion
    GIT_REPOSITORY https://github.com/corrosion-rs/corrosion.git
    GIT_TAG v0.6.1)
FetchContent_MakeAvailable(Corrosion)

corrosion_import_crate(MANIFEST_PATH core/Cargo.toml)
if(APPLE)
    corrosion_set_env_vars(plotview_core MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET})
endif()
corrosion_add_cxxbridge(plotview_bridge CRATE plotview_core FILES ffi.rs)
target_include_directories(plotview_bridge PUBLIC core/include)

enable_testing()
add_test(NAME core COMMAND cargo test --release --manifest-path ${CMAKE_SOURCE_DIR}/core/Cargo.toml)
add_subdirectory(app)
