cmake_minimum_required(VERSION 3.20)
project(nyfs LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

find_package(Fuse3 REQUIRED)

include(FetchContent)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.14.1
)
FetchContent_MakeAvailable(spdlog)

add_executable(nyfs
    src/main.cpp
    src/fuse_ops.cpp
    src/fs_context.cpp
    src/memory_backend.cpp
    src/handle_table.cpp
    src/trash.cpp
)

target_include_directories(nyfs PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_compile_definitions(nyfs PRIVATE
    FUSE_USE_VERSION=35
)

target_compile_options(nyfs PRIVATE
    -Wall -Wextra -Wpedantic
)

target_link_libraries(nyfs PRIVATE
    PkgConfig::FUSE3
    spdlog::spdlog
)
