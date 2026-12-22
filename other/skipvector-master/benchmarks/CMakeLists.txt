include_directories(dependencies)

add_executable(db_bench db_bench.cc ${CC_FILES}
  dependencies/skipvector/env.cc dependencies/util/histogram.cc
  dependencies/util/testutil.cc)

add_executable(db_concurrent_test db_concurrent_test.cc ${CC_FILES}
  dependencies/skipvector/env.cc dependencies/util/testutil.cc)

# Needed by port_stdcxx.h
find_package(Threads REQUIRED)
target_link_libraries(db_bench Threads::Threads)
target_link_libraries(db_concurrent_test Threads::Threads)