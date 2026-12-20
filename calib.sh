#!/bin/zsh
# measure candidates-per-solution at a given height, summed over all k = 3,6 mod 9
H=$1
tot_c=0; tot_s=0
for k in $(python3 -c "print(' '.join(str(k) for k in range(1,1001) if k%9 in (3,6)))"); do
  for kk in $k -$k; do
    line=$(./cubes $kk 1 $((H+2)) $H 2>&1 | tr '\r' '\n' | tail -1)
    c=$(echo $line | sed 's/.*candidates=\([0-9]*\).*/\1/')
    s=$(echo $line | sed 's/.*solutions=\([0-9]*\).*/\1/')
    tot_c=$((tot_c+c)); tot_s=$((tot_s+s))
  done
done
echo "$H $tot_c $tot_s"
