#!/bin/bash
# 量「這台機器」在不同 worker 數下的抽樣速率，用來決定要開幾個。
#
#   ./campaign/bench.sh [每組秒數] [worker數...]
#
#   例:  ./campaign/bench.sh              預設 30 秒，測 4 8 16 32
#        ./campaign/bench.sh 60 8 16 22 44
#
# 每核速度與擴展效率各機器差很多（單核快但核少，可能贏過單核慢但核多），
# 所以不要照抄別台的設定 —— 在你要長跑的那台上實際量一次。
set -u
cd "$(dirname "$0")/.." || exit 1

SECS=${1:-30}
shift 2>/dev/null || true
if [ "$#" -gt 0 ]; then LIST="$*"; else LIST="4 8 16 32"; fi

case "$SECS" in ''|*[!0-9]*) echo "秒數要是整數: $SECS" >&2; exit 1;; esac

[ -x ./rsearch ] || { echo "找不到 ./rsearch —— 先跑 ./build.sh" >&2; exit 1; }
if [ -n "$(bash campaign/pids.sh)" ]; then
    echo "目前有一輪在跑，會干擾測量。先 ./campaign/STOP.sh 停掉再測。" >&2
    exit 1
fi

if [ "$(uname)" = Darwin ]; then CORES=$(sysctl -n hw.ncpu); else CORES=$(nproc); fi
echo
echo "  機器核心數 (nproc): $CORES     每組測 ${SECS}s"
echo "  ------------------------------------------------------------"
printf "  %8s  %14s  %14s  %10s\n" "worker" "總速率/s" "每worker/s" "擴展效率"
echo "  ------------------------------------------------------------"

TMP=campaign/bench.tmp          # inside the project folder, like everything else
base=""
for W in $LIST; do
    : > "$TMP"
    for i in $(seq 1 "$W"); do
        S=$(( (RANDOM << 15) + RANDOM + $(date +%s) + i * 7919 ))
        ./rsearch 114 2e16 20000000 6666666666666 100000 "$SECS" $S >> "$TMP" 2>/dev/null &
    done
    wait
    read -r tot per <<EOF
$(awk -v w="$W" -v s="$SECS" '
    /candidates=/ { match($0, /candidates=[0-9]+/)
                    c += substr($0, RSTART + 11, RLENGTH - 11) }
    END { printf "%.4g %.4g", c/s, c/s/w }' "$TMP")
EOF
    [ -z "$base" ] && base=$per
    eff=$(awk -v p="$per" -v b="$base" 'BEGIN{ printf "%.0f%%", 100*p/b }')
    printf "  %8s  %14s  %14s  %10s\n" "$W" "$tot" "$per" "$eff"
done
rm -f "$TMP"

echo "  ------------------------------------------------------------"
echo
echo "  怎麼看：「總速率」最大的那一列最快，但「擴展效率」掉得很兇就代表"
echo "  已經在互相搶資源（超執行緒或記憶體頻寬），多開的那幾個不太划算。"
echo "  共用機器上請留幾核給別人，不要挑到滿。"
echo
