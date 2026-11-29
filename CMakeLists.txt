cmake_minimum_required(VERSION 3.16)
project(JARVIS CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

# Find Raylib
find_package(raylib 5.0 QUIET)
if(NOT raylib_FOUND)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(RAYLIB raylib)
    endif()
endif()

if(APPLE AND NOT TARGET raylib AND NOT RAYLIB_FOUND)
    find_path(RAYLIB_INCLUDE_DIR raylib.h PATHS /opt/homebrew/include /usr/local/include)
    find_library(RAYLIB_LIBRARY raylib PATHS /opt/homebrew/lib /usr/local/lib)
endif()

add_executable(jarvis src/main.cpp)
target_include_directories(jarvis PRIVATE src)

if(TARGET raylib)
    target_link_libraries(jarvis PRIVATE raylib)
elseif(RAYLIB_FOUND)
    target_include_directories(jarvis PRIVATE ${RAYLIB_INCLUDE_DIRS})
    target_link_libraries(jarvis PRIVATE ${RAYLIB_LIBRARIES})
elseif(RAYLIB_LIBRARY)
    target_include_directories(jarvis PRIVATE ${RAYLIB_INCLUDE_DIR})
    target_link_libraries(jarvis PRIVATE ${RAYLIB_LIBRARY} "-framework OpenGL" "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
endif()
