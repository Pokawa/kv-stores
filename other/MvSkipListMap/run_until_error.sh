#!/bin/bash

# gradle runConctest -Pargs=abc cdf
# gradle runNumactlConctest -Pargs="-w 1000 -e 5220"

let i=0 

outputFile="out"
rm $outputFile

while true; do 
    echo "################### $i" | tee -a $outputFile; 
    gradle runConctest -q | tee -a $outputFile
    if [ $# = 0 ] && [ ${PIPESTATUS[0]} != 0 ]; then 
       break
    fi 
    i=$(($i+1))
done

