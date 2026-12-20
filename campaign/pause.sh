#!/bin/bash
# Freeze the workers (SIGSTOP) -- memory and progress are kept.
cd "$(dirname "$0")/.."
pids=$(bash campaign/pids.sh)
[ -z "$pids" ] && { echo "沒有 worker 在跑，不用暫停"; exit 0; }
kill -STOP $pids && echo "已暫停 $(echo "$pids" | wc -w | tr -d ' ') 個 worker (CPU 歸零，進度保留)"
echo "繼續跑：./campaign/resume.sh"
echo "注意：波段時限算的是真實時間，暫停越久，這一段剩下的抽樣時間就越少。"
