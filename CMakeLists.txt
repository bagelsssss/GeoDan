cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(GeoDan VERSION 1.0.0)

set(GEODAN_CORE_SOURCES
    src/core/audio/AudioAnalyzer.cpp
    src/core/hitboarder/LevelParser.cpp
    src/core/hitboarder/PhysicsEngine.cpp
    src/core/hitboarder/HitboarderAnalyzer.cpp
    src/core/memory/MemoryAnalyzer.cpp
    src/core/gdodcd/GDodcdAnalyzer.cpp
    src/core/dan/DanAnalyzer.cpp
    src/core/GeoDanEngine.cpp
)

if(WIN32 OR ANDROID OR APPLE)
    file(GLOB_RECURSE MOD_SOURCES
        src/*.cpp
    )
    list(FILTER MOD_SOURCES EXCLUDE REGEX "src/cli/.*")

    add_library(${PROJECT_NAME} SHARED ${MOD_SOURCES})
    target_include_directories(${PROJECT_NAME} PRIVATE src src/core)

    add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
    setup_geode_mod(${PROJECT_NAME})
else()
    add_executable(geodan-cli
        src/cli/geodan-cli.cpp
        ${GEODAN_CORE_SOURCES}
    )
    target_include_directories(geodan-cli PRIVATE src src/core)
endif()
