#!/bin/bash

parser_path=../MvSkipListMap
trace_file=trace.txt
build_dir=build

cmake --build ${build_dir} --config Release --target db_concurrent_test
./${build_dir}/benchmarks/db_concurrent_test

mv ${trace_file} ${parser_path}/${trace_file}

cd ${parser_path}
gradle runConctest
