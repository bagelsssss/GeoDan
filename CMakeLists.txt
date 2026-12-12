cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(GeoDan VERSION 1.0.0)

set(GEODAN_CORE_SOURCES
    src/core/audio/AudioAnalyzer.cpp
    src/core/boarder/BoarderGeometry.cpp
    src/core/gdkernel/GdCubeKernel.cpp
    src/core/pathfinder/RestartSearch.cpp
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
    # fmt for the CLI: use an installed copy if present, otherwise fetch it.
    # The Geode mod build gets fmt through Geode's CPM setup instead.
    find_package(fmt QUIET)
    if(NOT fmt_FOUND)
        include(FetchContent)
        FetchContent_Declare(fmt
            GIT_REPOSITORY https://github.com/fmtlib/fmt.git
            GIT_TAG 11.0.2)
        FetchContent_MakeAvailable(fmt)
    endif()
    target_include_directories(geodan-cli PRIVATE src src/core)
    target_link_libraries(geodan-cli PRIVATE fmt::fmt)

    # Unit checks for the boarder geometry (not part of the mod build).
    add_executable(geodan-boarder-tests
        tests/boarder_tests.cpp
        src/core/boarder/BoarderGeometry.cpp
    )
    target_include_directories(geodan-boarder-tests PRIVATE src src/core)

    add_executable(geodan-pathfinder-tests
        tests/pathfinder_tests.cpp
        src/core/pathfinder/RestartSearch.cpp
    )
    target_include_directories(geodan-pathfinder-tests PRIVATE src src/core)
endif()
