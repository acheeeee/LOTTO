#!/bin/zsh
cd "$(dirname "$0")/.."
T=280
i=0
run(){ ./rsearch 114 $1 $2 4 $T $3 > run2/h$2_$3.out 2> run2/h$2_$3.err & }
# frontier comparison (3 cores)
run 1e10 1e16 101; run 1e10 1e16 102; run 1e10 1e16 103
# one decade up (2 cores)
run 1e11 1e17 201; run 1e11 1e17 202
# two decades up (2 cores)
run 1e12 1e18 301; run 1e12 1e18 302
# as high as 128-bit Delta allows (3 cores)
run 5e12 5e18 401; run 5e12 5e18 402; run 5e12 5e18 403
wait
echo done > run2/DONE
