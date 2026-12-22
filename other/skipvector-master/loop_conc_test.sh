#!/bin/bash

set -e

build_dir=build


cmake --build ${build_dir} --config Debug --target db_concurrent_test

for i in {1..100}
do
  ./${build_dir}/benchmarks/db_concurrent_test
done