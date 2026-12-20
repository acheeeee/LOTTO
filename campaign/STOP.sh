#!/bin/bash
# End the campaign started from THIS directory, and nothing else.
#
# Shared-server safety: no `pkill -f`.  Pattern matching on command lines can hit
# another user's process, or a second copy of this repo in a different folder.  The
# driver is found through the pid file it wrote, and the workers through pids.sh,
# which matches our own uid and this checkout's absolute binary path.
#
# The driver goes first, so it cannot start the next band, then the workers get
# SIGTERM -- which they catch, printing their tally before exiting, so the band's
# candidates are recorded instead of thrown away.
cd "$(dirname "$0")/.." || exit 1

if [ -f campaign/run.pid ]; then
    p=$(cat campaign/run.pid 2>/dev/null)
    case "$p" in
        ''|*[!0-9]*) ;;                       # junk in the file: ignore it
        *)
            # only if it is alive, ours, and really this directory's driver
            if kill -0 "$p" 2>/dev/null && \
               ps -p "$p" -o args= 2>/dev/null | grep -q 'campaign/run\.sh'; then
                kill -TERM "$p" 2>/dev/null
            fi ;;
    esac
    rm -f campaign/run.pid
fi

pids=$(bash campaign/pids.sh)
if [ -n "$pids" ]; then
    kill -CONT $pids 2>/dev/null      # a paused worker cannot act on SIGTERM
    kill -TERM $pids 2>/dev/null
    for _ in 1 2 3 4 5 6 7 8 9 10; do
        sleep 1
        [ -z "$(bash campaign/pids.sh)" ] && break
    done
    left=$(bash campaign/pids.sh)
    [ -n "$left" ] && kill -KILL $left 2>/dev/null
fi

echo "campaign stopped $(date)" | tee -a campaign/log.txt
