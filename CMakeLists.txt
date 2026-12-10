cmake_minimum_required(VERSION 3.21)

if (CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "" FORCE)
endif()

project(Holdify VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

set(GDSOLVER_BUILD_DP OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    gdsolver_upstream
    GIT_REPOSITORY https://github.com/gdsolver/gdsolver.git
    GIT_TAG cbf5010b5a039d5335823153168fa9ae39f4f982
    GIT_SHALLOW FALSE
)
FetchContent_GetProperties(gdsolver_upstream)
if (NOT gdsolver_upstream_POPULATED)
    FetchContent_Populate(gdsolver_upstream)
endif()

add_subdirectory(
    ${gdsolver_upstream_SOURCE_DIR}/dp
    ${CMAKE_CURRENT_BINARY_DIR}/gdsolver-dp
    EXCLUDE_FROM_ALL
)

if (WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(gdsolver_dpcore PRIVATE -fno-lto)
endif()

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK. Set GEODE_SDK to your Geode SDK directory.")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
target_link_libraries(${PROJECT_NAME} gdsolver_dpcore)
setup_geode_mod(${PROJECT_NAME})
