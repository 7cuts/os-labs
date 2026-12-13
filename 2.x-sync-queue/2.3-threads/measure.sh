#!/usr/bin/env bash

# скрипт и makefile мне нагенерил клод.... я в этом вообще не силён....

BIN_DIR=build
PREFIX=thread-example

make || exit 1

OUT=results.csv
echo "sync,n,secs,iters_asc,iters_desc,iters_eq,swaps_0,swaps_1,swaps_2" > "$OUT"

SECS=10


for sync in mutex spinlock rwlock rwlock_prefer_writer; do
    for n in 100 1000 10000 100000; do
        echo ":: $sync N=$n T=${SECS}s"
        out=$("$BIN_DIR/$PREFIX-$sync" "$n" "$SECS")
        echo "$out"

        # из строки "iters ... = a b c   swaps = x y z" берём все числа
        nums=$(grep '^iters' <<<"$out" | grep -oE '[0-9]+' | paste -sd,)
        echo "$sync,$n,$SECS,$nums" >> "$OUT"
    done
done