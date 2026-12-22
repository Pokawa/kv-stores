#!/bin/bash

lines=$(cat $1.txt)
keys=$2
duration=30000
gets=$3
puts=$4
let removes=100-$gets-$puts
echo Scenario $1, keys $keys, duration $duration, gets $gets, puts $puts, removes $removes

timeout=$((duration/1000 + 5))
retries=10
tmp_file="tmp.log"

# headers
printf "Threads,"
for line in $lines
do
  printf "$line,"
done
printf "\n"

for thread_count in 2 4 8 12 16 24 32 48
do
        printf "$thread_count,"
        for line in $lines
        do
                for reps in {1..10}
                do
                        result=$(timeout $timeout numactl -N 0 -m 0 ./conc_bench --threads=$thread_count --keys=$keys --duration=$duration --gets=$gets --puts=$puts  --map=$1_$line  2> /dev/null)
                        if [ $? -eq 0 ]; then
                                printf "$result"
                                break
                        fi
                done
        printf ","
        done
        printf "\n"
done