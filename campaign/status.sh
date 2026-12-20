#!/bin/bash
# ./campaign/status.sh      看一次
# ./campaign/status.sh -w   每 30 秒更新，Ctrl-C 離開
cd "$(dirname "$0")/.."
if [ "${1:-}" = "-w" ]; then
  while :; do clear; python3 campaign/status.py; sleep 30; done
else
  python3 campaign/status.py
fi
