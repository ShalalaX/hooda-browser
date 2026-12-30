cmake_minimum_required(VERSION 3.20)

project(Hooda VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(APPLE AND EXISTS "/opt/homebrew")
    list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew")
endif()

find_package(Perl REQUIRED)
find_program(GPERF_EXECUTABLE gperf REQUIRED)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network PrintSupport Xml Core5Compat OpenGL OpenGLWidgets)
find_package(JPEG REQUIRED)
find_package(GIF REQUIRED)
find_package(PNG REQUIRED)
find_package(ZLIB REQUIRED)

option(NEONEXUS_BUILD_ENGINE "Build Neo Nexus KHTML rendering engine" ON)
option(NEONEXUS_BUILD_BROWSER "Build Neo Nexus desktop browser shell" ON)

# Phase 1a: Standalone KJS + WTF runtime (legacy fallback)
include(cmake/NeoNexusKJS.cmake)

# Phase 2: NexusJS modern ES2023+ runtime (QuickJS-ng, zero V8/SpiderMonkey/JSC)
include(cmake/NeoNexusQuickJS.cmake)

# Phase 1b: Decoupled KHTML engine (Qt 6, zero KF5)
if(NEONEXUS_BUILD_ENGINE)
    include(cmake/NeoNexusEngine.cmake)
endif()

# Phase 1c: Neo Nexus desktop browser shell
if(NEONEXUS_BUILD_BROWSER)
    add_subdirectory(app)
endif()
