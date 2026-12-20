#!/bin/zsh
cd "$(dirname "$0")/.."
D=2000000
B=2000000000000000      # 2e15  (published complete search went to 1e15)
for id in 0 1 2 3 4; do
  ./cubes  114 1 $D $B 5 $id > run1/pos_$id.out 2> run1/pos_$id.err &
  ./cubes -114 1 $D $B 5 $id > run1/neg_$id.out 2> run1/neg_$id.err &
done
wait
echo "ALL DONE" > run1/DONE
