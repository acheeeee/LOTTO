#!/bin/bash
# Print the PIDs of OUR workers only.  argv[0] must be the binary itself: a plain
# `pkill -f 'rsearch 114'` would also match the campaign driver, whose command line
# mentions it, and freeze or kill the driver by accident.
ps -A -o pid=,args= | awk '$2 ~ /rsearch$/ && $3 == 114 { print $1 }'
