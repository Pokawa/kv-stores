find_package(Threads REQUIRED)
add_executable(conc_bench conc_bench.cc structure_factory.h)
target_link_libraries(conc_bench Threads::Threads Map)

add_executable(conc_test conc_test.cc structure_factory.h)
target_link_libraries(conc_test Threads::Threads Map)

add_executable(temp temp.cc structure_factory.h)
target_link_libraries(temp Map)

file(GLOB_RECURSE DEPENDENCIES_HEADERS dependencies/util/*.h)
file(GLOB_RECURSE DEPENDENCIES_SOURCES dependencies/util/*.cc)
add_executable(db_bench db_bench.cc structure_factory.h ${DEPENDENCIES_HEADERS} ${DEPENDENCIES_SOURCES})
target_link_libraries(db_bench Threads::Threads Map)
