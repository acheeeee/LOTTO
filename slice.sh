#!/bin/zsh
# Is a THIN SLICE (d << B) as productive per candidate as a COMPLETE sweep (d ~ B)?
#
# This is the decisive question for random sampling.  Expected solutions per
# candidate is what decides whether sampling beats sweeping, because a thin
# slice costs ~1.4 ns per candidate while a complete sweep costs ~128 ns
# (the d-loop dominates once d ~ B).
#
# usage: slice.sh D B     -- sums over every k = 3,6 mod 9 up to 1000, both signs
D=$1
B=$2
tot_c=0; tot_s=0
for k in $(python3 -c "print(' '.join(str(k) for k in range(1,1001) if k%9 in (3,6)))"); do
  for kk in $k -$k; do
    line=$(./cubes $kk 1 $D $B 2>&1 | tr '\r' '\n' | tail -1)
    c=$(echo $line | sed 's/.*candidates=\([0-9]*\).*/\1/')
    s=$(echo $line | sed 's/.*solutions=\([0-9]*\).*/\1/')
    tot_c=$((tot_c+c)); tot_s=$((tot_s+s))
  done
done
python3 -c "
surv=$tot_c; sols=$tot_s; D=$D; B=$B
dens=0.008392
cand=surv/dens
print(f'D={D:<12} B={B:<12} candidates={cand:.4g}  solutions={sols}', end='')
if sols: print(f'  -> {cand/sols:.4g} candidates/solution  = {cand/sols/B:.3f} x B')
else:    print('  -> no solutions (need a bigger run)')
"
