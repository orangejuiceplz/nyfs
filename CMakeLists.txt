cmake_minimum_required(VERSION 3.20)
project(nyfs LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(NYFS_ENABLE_MEMORY "Build with memory backend" ON)
option(NYFS_ENABLE_LOCAL "Build with local backend" ON)
option(NYFS_ENABLE_GDRIVE "Build with Google Drive backend" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

find_package(Fuse3 REQUIRED)

include(FetchContent)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.14.1
)

FetchContent_Declare(
    tomlplusplus
    GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
    GIT_TAG v3.4.0
)

FetchContent_MakeAvailable(spdlog tomlplusplus)

set(NYFS_SOURCES
    src/main.cpp
    src/fuse_ops.cpp
    src/fs_context.cpp
    src/handle_table.cpp
    src/trash.cpp
    src/config.cpp
)

if(NYFS_ENABLE_MEMORY)
    list(APPEND NYFS_SOURCES src/memory_backend.cpp)
endif()

if(NYFS_ENABLE_LOCAL)
    list(APPEND NYFS_SOURCES src/local_backend.cpp)
endif()

add_executable(nyfs ${NYFS_SOURCES})

target_include_directories(nyfs PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_compile_definitions(nyfs PRIVATE
    FUSE_USE_VERSION=35
    $<$<BOOL:${NYFS_ENABLE_MEMORY}>:NYFS_HAS_MEMORY>
    $<$<BOOL:${NYFS_ENABLE_LOCAL}>:NYFS_HAS_LOCAL>
    $<$<BOOL:${NYFS_ENABLE_GDRIVE}>:NYFS_HAS_GDRIVE>
)

target_compile_options(nyfs PRIVATE
    -Wall -Wextra -Wpedantic
)

target_link_libraries(nyfs PRIVATE
    PkgConfig::FUSE3
    spdlog::spdlog
    tomlplusplus::tomlplusplus
)
