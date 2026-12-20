#!/bin/bash
# Print the PIDs of OUR workers, and only ours.
#
# On a shared lab server this has to be narrow on two axes at once:
#   1. own user only          -- `ps -A` lists every user's processes, and if the
#                                lab shares one account, signalling them would hit
#                                a colleague's job.
#   2. this directory only    -- matched against the absolute path of the binary
#                                this very checkout launches, so a second copy of
#                                the repo elsewhere is left completely alone.
# argv[0] must be that exact path: a plain `pkill -f 'rsearch 114'` would also
# match the campaign driver, whose own command line mentions it.
cd "$(dirname "$0")/.." || exit 1
BIN="$PWD/rsearch"

# index() is a plain substring search, not a regex, so a path containing spaces or
# regex metacharacters is still matched literally.
ps -u "$(id -u)" -o pid=,args= 2>/dev/null | awk -v bin="$BIN" '
{
    pid = $1; a = ""
    for (i = 2; i <= NF; i++) a = a (i > 2 ? " " : "") $i
    if (index(a, bin " 114 ") == 1) print pid
}'
