#!/bin/bash

let i=0 

outputFile="out"
rm $outputFile

while true; do 
    echo "################### $i" | tee -a $outputFile; 
    # numactl -N 0 -C 0-3 gradle run -q | tee -a $outputFile
    gradle runNumactlConctest -q | tee -a $outputFile
    if [ $# = 0 ] && [ ${PIPESTATUS[0]} != 0 ]; then 
       break
    fi 
    i=$(($i+1))
done

