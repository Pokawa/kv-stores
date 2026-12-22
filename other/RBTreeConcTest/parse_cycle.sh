#!/bin/bash

file="cycle_raw"

tsFirst() {
    local regex="(.+)(\[(.+)\/(.+)\])"

    while read p; do
    #   echo "$p"
        if [[ $p =~ $regex ]]; then
            main="${BASH_REMATCH[1]}"
            minTs="${BASH_REMATCH[3]}"
            maxTs="${BASH_REMATCH[4]}"
            
            echo "$minTs $maxTs $main"
        else
            echo "doesn't match"
        fi
    done <$1
}

isRealTime() {
    local aMinTs=$(echo $1|cut -d " " -f1)
    local aMaxTs=$(echo $1|cut -d " " -f2)
    local aOp=$(echo $1|cut -d " " -f3)
    
    local bMinTs=$(echo $2|cut -d " " -f1)
    local bMaxTs=$(echo $2|cut -d " " -f2)
    local bOp=$(echo $2|cut -d " " -f3)
    
#     echo "## $aOp $bOp"
    
    if [[ $aMaxTs -le $bMinTs ]]; then
        echo "$aOp -> $bOp"
    fi
}

getRealTime() {
    local data=$(printf "%b" "$1")
    local data2=$(printf "%b" "$1")
    
#     printf "%b" "$data"
#     exit
    
    local let i=1
    while read p; do
        while read q; do
            local ret=$(isRealTime "$p" "$q")
            if [[ ! -z "$ret" ]]; then
                echo "$ret"
            fi
        done < <(printf "%b" "$data2"|tail -n +$i)
        i=$(($i + 1))
    done < <(printf "%b" "$data")
}

out=$(tsFirst "$file")

out=$(printf "%b" "$out" | sort -n)

printf "%b" "$out\n"

getRealTime "$out"

