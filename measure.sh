#!/bin/zsh
# measure.sh D B [jobs] -- exact candidates & solutions summed over every
# k = 3,6 mod 9 in 1..1000, both signs.  Answers: how many candidates must be
# examined per solution found, at height B, when d is restricted to <= D.
D=$1; B=$2; J=${3:-10}
python3 -c "
ks=[k for k in range(1,1001) if k%9 in (3,6)]
print('\n'.join(f'{s*k}' for k in ks for s in (1,-1)))" > /tmp/klist.txt
cat /tmp/klist.txt | xargs -P $J -I{} sh -c "./cubes {} 1 $D $B 2>&1 | tr '\r' '\n' | tail -1" > /tmp/mout.txt
python3 -c "
import re
c=s=0
for L in open('/tmp/mout.txt'):
    m=re.search(r' candidates=(\d+) +solutions=(\d+)',L)
    if m: c+=int(m.group(1)); s+=int(m.group(2))
D,B=$D,$B
print(f'D={D:<11} B={B:<11} candidates={c:<13} solutions={s:<5}', end='')
print(f' -> {c/s:.4g} cand/sol = {c/s/B:.3f} x B' if s else ' -> none')
"
