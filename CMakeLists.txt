cmake_minimum_required(VERSION 3.13)
project(ordered_map)

set(CMAKE_CXX_STANDARD 17)
set(LINKER_LANGUAGE CXX)
set(ENABLE_TESTING OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS "-Wall -Wextra -latomic")
#-fpermissive
set(CMAKE_CXX_FLAGS_DEBUG "-g")
set(CMAKE_CXX_FLAGS_RELEASE "-O3")

add_subdirectory(src)
add_subdirectory(benchmark)

if (ENABLE_TESTING)
    add_subdirectory(test)
endif()
