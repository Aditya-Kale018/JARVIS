cmake_minimum_required(VERSION 3.16)
project(JARVIS CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

file(GLOB_RECURSE JARVIS_CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/src/core/*.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/*.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation/*.cpp
    ${CMAKE_SOURCE_DIR}/src/persistence/*.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/*.cpp
    ${CMAKE_SOURCE_DIR}/src/app/*.cpp
)

add_library(jarvis_core ${JARVIS_CORE_SOURCES})
target_include_directories(jarvis_core PUBLIC ${CMAKE_SOURCE_DIR}/include)

add_executable(jarvis src/main.cpp)
target_link_libraries(jarvis PRIVATE jarvis_core)

enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/*.cpp)
add_executable(jarvis_tests ${TEST_SOURCES})
target_link_libraries(jarvis_tests PRIVATE jarvis_core)
target_include_directories(jarvis_tests PRIVATE ${CMAKE_SOURCE_DIR}/include)
add_test(NAME jarvis_unit_tests COMMAND jarvis_tests)
