#!/bin/bash
# End the campaign.  The driver goes first so it cannot start the next band, then
# the workers get SIGTERM -- which they now catch, printing their tally before they
# exit, so the band's candidates are recorded instead of thrown away.
cd "$(dirname "$0")/.."
pkill -f 'campaign/run.sh' 2>/dev/null
pids=$(bash campaign/pids.sh)
if [ -n "$pids" ]; then
  kill -CONT $pids 2>/dev/null       # a paused worker cannot act on SIGTERM
  kill -TERM $pids 2>/dev/null
  for _ in 1 2 3 4 5 6 7 8 9 10; do
    sleep 1; [ -z "$(bash campaign/pids.sh)" ] && break
  done
  left=$(bash campaign/pids.sh)
  [ -n "$left" ] && kill -KILL $left 2>/dev/null
fi
echo "campaign stopped $(date)" | tee -a campaign/log.txt
