#!/bin/bash
# Random-sampling campaign for x^3 + y^3 + z^3 = 114.
#
#   ./campaign/run.sh [時間] [波段] [worker數] [Pmax]
#
#     時間      30m  6h  3d  90s  3600  inf          (預設 8h)
#     波段      all = 依實測比例分配五段
#               或單一高度，例如 2e16                 (預設 all)
#     worker數  同時跑幾個行程                        (預設 auto)
#     Pmax      質數池上限，決定能組出多少個相異 d     (預設 1000000)
#               不要調回 100000：那樣整個 d 空間只含 2.2e15
#               個相異候選，而一組期望解要 9e15 個 —— 等於
#               抽到天荒地老也只有 24% 機率，十天就抽完了。
#               1000000 把空間放大到 1.0e17（11.6 組期望解
#               的份量），代價只有 4% 速度。實測數據見 指令.txt
#
#   例:
#     ./campaign/run.sh 3h              出門三小時
#     ./campaign/run.sh 3h 2e16 4       三小時，全押最划算的高度，只用 4 核
#     ./campaign/run.sh inf 2e16        一直跑，直到你叫停
#
# Band allocation follows the measured hit rate (probability per candidate ~ 1/B):
# half the time goes to the band just above the published frontier, because that
# is where each draw is worth the most.  The rest hedges the possibility that the
# real frontier is higher than the 10^16 that published work verifiably covers.
set -u
cd "$(dirname "$0")/.."

DUR=${1:-8h}
BAND=${2:-all}
W=${3:-auto}
PMAX=${4:-1000000}
LOG=campaign/log.txt
SUM=campaign/summary.txt
SCHED=campaign/schedule.txt

# ---- 時間 -> 秒（或字串 inf）----
SECS=$(awk -v s="$DUR" 'BEGIN{
  if (s=="inf"||s=="INF"){print "inf"; exit}
  u=substr(s,length(s)); n=substr(s,1,length(s)-1)
  if (u!="d"&&u!="h"&&u!="m"&&u!="s") { n=s; u="s" }
  if (n !~ /^[0-9]*\.?[0-9]+$/) { print "bad"; exit }
  v = (u=="d") ? n*86400 : (u=="h") ? n*3600 : (u=="m") ? n*60 : n
  if (v < 1) { print "bad"; exit }
  printf "%d", v
}')
[ "$SECS" = bad ] && { echo "時間格式看不懂: $DUR  (可用 30m / 6h / 3d / 1800 / inf)" >&2; exit 1; }

# ---- worker 數 ----
if [ "$W" = auto ]; then
  if [ "$(uname)" = Darwin ]; then tot=$(sysctl -n hw.ncpu); else tot=$(nproc); fi
  W=$(( tot > 3 ? tot - 2 : 1 ))     # leave a couple of cores for the user
fi
case "$W" in ''|*[!0-9]*) echo "worker 數要是數字: $W" >&2; exit 1;; esac
case "$PMAX" in ''|*[!0-9]*) echo "Pmax 要是數字: $PMAX" >&2; exit 1;; esac
[ "$PMAX" -lt 1000 ] && { echo "Pmax 太小（至少 1000）" >&2; exit 1; }
[ "$W" -lt 1 ] && { echo "worker 數至少 1" >&2; exit 1; }

# ---- 安全檢查 ----
[ -x ./rsearch ] || { echo "找不到 ./rsearch —— 先跑 ./build.sh 編譯" >&2; exit 1; }
BIN="$PWD/rsearch"          # absolute: lets pids.sh match THIS checkout only
if [ -n "$(bash campaign/pids.sh)" ]; then
  echo "已經有 worker 在跑了。先 ./campaign/status.sh 看狀況，或 ./campaign/STOP.sh 停掉。" >&2
  exit 1
fi

# ---- 波段排程；status.sh 讀這個檔，所以顯示的永遠是「實際在跑的」 ----
hts=(2e16 5e16 1.5e17 5e17 2e18)
fracs=(0.5 0.1875 0.125 0.125 0.0625)
CYCLE=$SECS; ONCE=1
[ "$SECS" = inf ] && { CYCLE=28800; ONCE=0; }   # inf: 8 小時為一輪，無限重複

: > $SCHED
if [ "$BAND" = all ]; then
  for i in 0 1 2 3 4; do
    t=$(awk -v c="$CYCLE" -v f="${fracs[$i]}" 'BEGIN{v=c*f; printf "%d", (v<1?1:v)}')
    echo "${hts[$i]} $t" >> $SCHED
  done
else
  echo "$BAND $CYCLE" >> $SCHED
fi

echo $$ > campaign/run.pid
trap 'rm -f campaign/run.pid' EXIT

echo "campaign started $(date)  [時間=$DUR 波段=$BAND workers=$W Pmax=$PMAX]" | tee -a $LOG
[ "$ONCE" -eq 0 ] && echo "  (無限模式：跑到你用 STOP.sh 叫停為止)" | tee -a $LOG

while :; do
  while read -r B T; do
    [ -z "$B" ] && continue
    DLO=$(awk -v b="$B" 'BEGIN{printf "%d", b/1e9}')
    DHI=$(awk -v b="$B" 'BEGIN{printf "%d", b/3000}')
    echo "=== band B=$B  d in [$DLO,$DHI]  ${T}s x ${W} workers  $(date) ===" | tee -a $LOG
    for i in $(seq 1 "$W"); do
      S=$(( (RANDOM << 15) + RANDOM + $(date +%s) + i * 7919 ))
      "$BIN" 114 "$B" "$DLO" "$DHI" $PMAX "$T" $S >> $LOG 2>> campaign/err.txt &
    done
    wait
    if grep -q SOLUTION $LOG; then
      grep SOLUTION $LOG > campaign/SOLUTION_FOUND.txt
      echo "SOLUTION FOUND -- stopping" | tee -a $LOG
      exit 0
    fi
  done < $SCHED
  [ "$ONCE" -eq 1 ] && break
done

echo "campaign finished $(date)" | tee -a $LOG
command -v python3 >/dev/null && python3 - <<'PY' | tee -a "$SUM"
import re
tot = {}
for L in open('campaign/log.txt'):
    m = re.search(r'B=([\d.eE+]+).*?candidates=(\d+)', L)
    if m:
        B = float(m.group(1)); tot[B] = tot.get(B, 0) + int(m.group(2))
p = sum(c / (0.45 * B) for B, c in tot.items())
print(f"TOTAL: {sum(tot.values()):,} candidates, cumulative chance ~ {p*100:.2f}%")
PY
exit 0
