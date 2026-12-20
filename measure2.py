#!/usr/bin/env python3
"""Does restricting d = x+y to a thin slice change how productive each
candidate is?  Counts DISTINCT solutions (a triple found via two different
pairs is one solution, not two) so the multiplicity confound is removed.

usage: measure2.py B D1 D2 ...
"""
import re, subprocess, sys, concurrent.futures as cf

B = sys.argv[1]
DS = sys.argv[2:]
KS = [s * k for k in range(1, 1001) if k % 9 in (3, 6) for s in (1, -1)]

def run(args):
    D, k = args
    p = subprocess.run(["./cubes", str(k), "1", str(D), B],
                       capture_output=True, text=True)
    cand = 0
    m = re.search(r" candidates=(\d+)", p.stderr)
    if m: cand = int(m.group(1))
    sols = set()
    for line in p.stdout.splitlines():
        g = re.search(r"x=(-?\d+)\s+y=(-?\d+)\s+z=(-?\d+)", line)
        if g:
            t = tuple(sorted(int(v) for v in g.groups()))
            if k < 0:                       # fold -k back onto +k
                t = tuple(sorted(-v for v in t))
            sols.add((abs(k), t))
    return D, cand, sols

if __name__ == '__main__':
    print(f"height B = {B};  'distinct' = unique (k, {{x,y,z}}) triples\n")
    Bf = float(B)
    print(f"{'d <= D':>12} {'candidates':>14} {'all distinct':>13} "
          f"{'top-decade':>11} {'cand/top-dec':>13} {'x B':>8}")
    prev = None
    rows = []
    with cf.ProcessPoolExecutor(max_workers=10) as ex:
        for D in DS:
            tot_c = 0; allsol = set(); inc = 0
            for d, c, s in ex.map(run, [(D, k) for k in KS], chunksize=8):
                tot_c += c; inc += len(s); allsol |= s
            n = len(allsol)
            top = sum(1 for _, t in allsol if max(abs(v) for v in t) > Bf / 10)
            ctop = 0.785 * tot_c          # share of candidates in the top decade
            rows.append((D, tot_c, inc, n, top, ctop))
            print(f"{D:>12} {tot_c:>14,} {n:>13} {top:>11} "
                  f"{ctop/top:>13,.0f} {ctop/top/Bf:>8.4f}" if top else
                  f"{D:>12} {tot_c:>14,} {n:>13} {top:>11} {'-':>13} {'-':>8}")

    print("\nmarginal view, TOP-DECADE solutions only (what each extra decade of d buys):")
    for i in range(1, len(rows)):
        dC = 0.785 * (rows[i][1] - rows[i-1][1])
        dS = rows[i][4] - rows[i-1][4]
        if dS:
            print(f"  d in ({rows[i-1][0]:>8}, {rows[i][0]:>8}] : "
                  f"{dC:>14,.0f} candidates -> {dS:>3} new solutions "
                  f"= {dC/dS:>12,.0f} cand/solution")
