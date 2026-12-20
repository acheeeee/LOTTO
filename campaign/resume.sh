#!/bin/bash
# Thaw the workers (SIGCONT) -- sampling continues from exactly where it stopped.
cd "$(dirname "$0")/.."
pids=$(bash campaign/pids.sh)
[ -z "$pids" ] && { echo "沒有 worker 可以繼續 (已跑完或已被停掉)"; exit 0; }
kill -CONT $pids && echo "已繼續 $(echo "$pids" | wc -w | tr -d ' ') 個 worker"
