add_subdirectory(memory)

file(GLOB_RECURSE HEADERS *.h)
file(GLOB_RECURSE SOURCES *.cpp)
add_library(Map INTERFACE)
target_include_directories(Map INTERFACE .)
target_sources(Map INTERFACE ${HEADERS} ${SOURCES})
target_link_libraries(Map INTERFACE Memory)