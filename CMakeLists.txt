cmake_minimum_required(VERSION 3.20)
project(nyfs LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(NYFS_ENABLE_MEMORY "Build with memory backend" ON)
option(NYFS_ENABLE_LOCAL "Build with local backend" ON)
option(NYFS_ENABLE_GDRIVE "Build with Google Drive backend" OFF)
option(NYFS_BUILD_KMOD "Build nyfs kernel module (out-of-tree)" OFF)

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
    src/core/main.cpp
    src/core/fuse_ops.cpp
    src/core/fs_context.cpp
    src/util/handle_table.cpp
    src/util/trash.cpp
    src/util/config.cpp
    src/backend/cache.cpp
    src/util/status_socket.cpp
)

if(NYFS_ENABLE_MEMORY)
    list(APPEND NYFS_SOURCES src/backend/memory_backend.cpp)
endif()

if(NYFS_ENABLE_LOCAL)
    list(APPEND NYFS_SOURCES src/backend/local_backend.cpp)
endif()

add_executable(nyfs ${NYFS_SOURCES})

target_include_directories(nyfs PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/shared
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

option(NYFS_BUILD_TESTS "Build unit tests" ON)

if(NYFS_BUILD_TESTS)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.5.2
    )
    FetchContent_MakeAvailable(Catch2)

    add_executable(nyfs_tests
        tests/test_inode.cpp
        tests/test_memory_backend.cpp
        tests/test_handle_table.cpp
        tests/test_cache.cpp
        tests/test_trash.cpp
        tests/test_local_backend.cpp
        src/backend/memory_backend.cpp
        src/util/handle_table.cpp
        src/backend/cache.cpp
        src/util/trash.cpp
        src/backend/local_backend.cpp
    )

    target_include_directories(nyfs_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/shared
    )

    target_compile_options(nyfs_tests PRIVATE
        -Wall -Wextra -Wpedantic
    )

    target_link_libraries(nyfs_tests PRIVATE
        Catch2::Catch2WithMain
    )

    include(CTest)
    include(Catch)
    catch_discover_tests(nyfs_tests)
endif()

# ── Kernel module (out-of-tree build) ────────────────────────────────────────
if(NYFS_BUILD_KMOD)
    set(KDIR "/lib/modules/${CMAKE_HOST_SYSTEM_VERSION}/build"
        CACHE PATH "Kernel build directory")

    add_custom_target(kmod ALL
        COMMAND ${CMAKE_COMMAND} -E env
            make -C ${KDIR} M=${CMAKE_SOURCE_DIR}/kmod modules
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/kmod
        COMMENT "Building nyfs.ko kernel module"
        VERBATIM
    )

    add_custom_target(kmod_clean
        COMMAND ${CMAKE_COMMAND} -E env
            make -C ${KDIR} M=${CMAKE_SOURCE_DIR}/kmod clean
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/kmod
        COMMENT "Cleaning nyfs.ko build artifacts"
        VERBATIM
    )
endif()
