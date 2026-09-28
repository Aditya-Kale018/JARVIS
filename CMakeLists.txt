cmake_minimum_required(VERSION 3.16)
project(JARVIS CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

file(GLOB SOURCES src/*.cpp)

add_executable(jarvis ${SOURCES})
target_include_directories(jarvis PRIVATE src)
