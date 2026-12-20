#!/usr/bin/env python3
"""Progress report for the x^3+y^3+z^3 = 114 random-sampling campaign.

Why this exists: rsearch only prints its tally when a band ENDS, so campaign/log.txt
stays empty for hours at a time.  Live progress therefore has to be reconstructed:

  finished bands -> exact candidate counts, parsed from the log
  running band   -> estimated as (CPU seconds burned) x RATE

CPU seconds, not wall seconds, on purpose: while the workers are paused they burn no
CPU, so the estimate simply stops advancing and no pause correction is needed.
"""
import re, os, sys, math, time, subprocess

# Measured 2026-12-20 with a 30 s probe running alongside the live 8-worker load:
#   candidates=13500031198 in 30.0s -> 4.5e8 cand/s per worker.
# Only used for the band in progress; finished bands use their exact logged counts.
RATE = 4.5e8
# Measured earlier: one solution per ~0.45 x B candidates (distinct, top-decade only).
HIT = 0.45

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(root)
LOG, SUM, RUN = 'campaign/log.txt', 'campaign/summary.txt', 'campaign/run.sh'


def dur(s):
    """Parse ps ELAPSED/TIME: [[dd-]hh:]mm:ss[.ss]"""
    d = 0.0
    if '-' in s:
        dd, s = s.split('-', 1)
        d = int(dd) * 86400
    p = [float(x) for x in s.split(':')]
    while len(p) < 3:
        p.insert(0, 0.0)
    return d + p[0] * 3600 + p[1] * 60 + p[2]


def workers():
    """Our own workers, from this directory only.

    Shared-server safety, same rule as campaign/pids.sh: restricted to this uid, and
    matched against the absolute path of the binary this checkout launches, so
    another user's job -- or a second copy of the repo elsewhere -- is never counted
    as ours and never reported as this run's progress.
    """
    binpath = os.path.join(root, 'rsearch')
    out = subprocess.run(['ps', '-u', str(os.getuid()),
                          '-o', 'pid=,stat=,etime=,time=,args='],
                         capture_output=True, text=True).stdout
    ws = []
    for line in out.splitlines():
        f = line.split(None, 4)
        if len(f) < 5:
            continue
        pid, stat, etime, cput, args = f
        if not args.startswith(binpath + ' 114 '):
            continue
        # Split only what follows the binary path, so a path containing spaces
        # cannot shift the argument positions: k B Dlo Dhi Pmax seconds seed
        a = args[len(binpath) + 1:].split()
        if len(a) < 6:
            continue
        ws.append(dict(pid=int(pid), stat=stat, el=dur(etime), cpu=dur(cput),
                       B=float(a[1]), budget=float(a[5])))
    return ws


def hms(s):
    s = int(max(0, s))
    h, m = s // 3600, (s % 3600) // 60
    return f"{h}h{m:02d}m" if h else f"{m}m{s % 60:02d}s"


def eng(x):
    return "0" if x <= 0 else f"{x:.3g}"


def bar(frac, n=24):
    frac = min(1.0, max(0.0, frac))
    k = int(round(frac * n))
    return '#' * k + '.' * (n - k)


# ---- the band schedule this run is actually following ----
sched = []
try:
    # run.sh writes the schedule it is actually running, so what is shown here is the
    # real run rather than whatever defaults happen to sit in the script.
    for line in open('campaign/schedule.txt'):
        p = line.split()
        if len(p) == 2:
            sched.append((float(p[0]), int(p[1])))
except OSError:
    pass

# ---- exact candidate counts from finished workers ----
done, log_lines = {}, []
try:
    log_lines = open(LOG).read().splitlines()
except OSError:
    pass
rate_sec = rate_cand = 0.0
for L in log_lines:
    q = re.search(r'B=([\d.eE+]+).*?candidates=(\d+)', L)
    if q:
        B = float(q.group(1))
        done[B] = done.get(B, 0) + int(q.group(2))
        # Self-calibration: every finished worker reports its own seconds and its own
        # candidate count, so the rate used for the live estimate is measured from the
        # campaign itself rather than from a probe that had to compete with it.
        t = re.search(r':\s+([\d.]+)s', L)
        if t:
            rate_sec += float(t.group(1))
            rate_cand += int(q.group(2))
rate_src = "預設值"
if rate_sec > 0 and rate_cand > 0:
    RATE = rate_cand / rate_sec
    rate_src = "由已完成波段回推"


def same(a, b):
    return abs(a - b) / max(a, b) < 0.01


def exact_for(B):
    return sum(c for b, c in done.items() if same(b, B))


ws = workers()
# The LAST start, not the first: the log is never truncated, so log_lines[0] is the
# oldest run ever and would be reported as "this one" forever after.
started, params = '?', ''
for L in reversed(log_lines):
    if L.startswith('campaign started '):
        rest = L[len('campaign started '):]
        started, _, params = rest.partition('  [')     # date  [時間=… 波段=… workers=…]
        params = params.rstrip(']')
        break
finished = any('campaign finished' in L for L in log_lines)
paused = bool(ws) and all(w['stat'].startswith('T') for w in ws)
solved = os.path.exists('campaign/SOLUTION_FOUND.txt') or \
    any('SOLUTION' in L for L in log_lines)

print()
print("  x^3 + y^3 + z^3 = 114   隨機抽樣進度")
print("  " + "-" * 52)

if solved:
    print("\n  *** 找到解了 ***\n")
    for L in log_lines:
        if 'SOLUTION' not in L:
            continue
        print("   ", L.strip())
        # Re-check with Python bignums.  The C code's algebra guarantees it, but a
        # claimed solution to an open problem is worth confirming independently.
        q = re.search(r'x=(-?\d+)\s+y=(-?\d+)\s+z=(-?\d+)', L)
        if q:
            x, y, z = (int(g) for g in q.groups())
            s = x**3 + y**3 + z**3
            print(f"      獨立驗算: x^3+y^3+z^3 = {s}"
                  f"   {'<<< 確認 = 114' if s == 114 else '!!! 不等於 114 -- 有問題'}")
    print()
    sys.exit(0)

if ws:
    state = "暫停中 (已凍結，繼續後接著跑)" if paused else "執行中"
    print(f"  狀態       {state}   {len(ws)} 個 worker")
elif finished:
    print("  狀態       已跑完")
else:
    print("  狀態       沒有 worker 在跑 (被停掉或已結束)")
print(f"  開始於     {started}")
if params:
    print(f"  本輪設定   {params}")

# ---- the band in progress ----
cur_est = 0.0
cur_B = None
if ws:
    cur_B = ws[0]['B']
    budget = ws[0]['budget']
    el = max(w['el'] for w in ws)
    cpu = sum(w['cpu'] for w in ws)
    cur_est = cpu * RATE
    idx = next((i for i, (b, _) in enumerate(sched) if same(b, cur_B)), None)
    which = f"第 {idx + 1}/{len(sched)} 段" if idx is not None else ""
    print()
    print(f"  目前波段   B = {eng(cur_B)}   {which}")
    print(f"    進度     [{bar(el / budget)}]  {100 * el / budget:5.1f}%"
          f"   {hms(el)} / {hms(budget)}")
    print(f"    已抽     約 {cur_est:.3g} 個候選   (由 CPU 時間推估，"
          f"速率 {RATE:.2e}/s {rate_src})")
    # Wall clock keeps running while paused; rsearch's budget is wall clock, so a
    # pause silently eats sampling time out of the band.  Show what it has cost.
    lost = el - cpu / len(ws)
    if lost > 60:
        print(f"    暫停代價 約 {hms(lost)} 的抽樣時間已被暫停吃掉"
              f" (波段時限算的是真實時間)")

# ---- every band ever recorded in this log, not just this run's schedule ----
# The log is never truncated, so candidates drawn by earlier runs still count: they
# were genuinely drawn, and the cumulative probability should include them.
print()
if done:
    print("  已記錄的波段 (精確值，含先前每一輪)")
    for b in sorted(done):
        c = done[b]
        print(f"    B = {eng(b):<9} {c:>22,} 個候選   期望解 {c / (HIT * b):.2e}")
else:
    print("  已記錄的波段 (精確值)   尚無 (一段跑完才會寫入)")

# ---- totals ----
# done holds only finished workers; the band in progress has not written anything
# yet, so adding cur_est double-counts nothing.
tot = sum(done.values()) + cur_est
exp = sum(c / (HIT * b) for b, c in done.items())
if cur_B:
    exp += cur_est / (HIT * cur_B)
print()
print("  累計")
print(f"    候選     約 {tot:.3g} 個")
ep = 100 * (1 - math.exp(-exp))
print(f"    期望解   {exp:.4f} 組" if exp >= 1e-4 else f"    期望解   {exp:.2e} 組", end="")
print(f"   ->  中獎機率約 {ep:.2f}%" if ep >= 0.01 else f"   ->  中獎機率約 {ep:.2e}%")
print("    結果     還沒找到")

# ---- time left ----
# Only this run's own lines matter here, so look after the last "campaign started".
tail = log_lines
for i in range(len(log_lines) - 1, -1, -1):
    if log_lines[i].startswith('campaign started'):
        tail = log_lines[i:]
        break
endless = any('無限模式' in L for L in tail)

if ws and not paused:
    print()
    if endless:
        print("  全部還要   無限模式 —— 跑到你用 ./campaign/STOP.sh 叫停為止")
    else:
        left = max(0, ws[0]['budget'] - max(w['el'] for w in ws))
        idx = next((i for i, (b, _) in enumerate(sched) if same(b, cur_B)), None)
        if idx is not None:
            left += sum(t for _, t in sched[idx + 1:])
        print(f"  全部還要   約 {hms(left)}   (預計 "
              f"{time.strftime('%m/%d %H:%M', time.localtime(time.time() + left))} 跑完)")
print()
