#!/usr/bin/env bash
# The classes of a live test file side by side, a game each (two at once: more would take the computer over):  tests/rygar/side_by_side.sh FILE.py [how many at once] [Class...]
set -uo pipefail
cd "$(dirname "$0")"
FILE=$1; AT_ONCE=${2:-2}; shift; shift || true
LOGS=$(mktemp -d /tmp/gt4_rygar_tests.XXXX)
CLASSES=${*:-$(grep -oP '^class \KTest\w+' "$FILE")}
export PYTHONDONTWRITEBYTECODE=1
printf '%s\n' $CLASSES | nice -n 10 xargs -P "$AT_ONCE" -I{} sh -c "timeout ${CLASS_SECONDS:-240} python3 $FILE {} > $LOGS/{} 2>&1; echo \$? > $LOGS/{}.rc"
BAD=0
for c in $CLASSES; do
    if [ "$(cat "$LOGS/$c.rc" 2>/dev/null)" = 0 ]; then echo "$c: $(grep '^Ran' "$LOGS/$c") OK"; else BAD=1; echo "$c: FAILED"; grep -v '^$' "$LOGS/$c" | tail -${LINES_SHOWN:-14}; fi
done
exit $BAD
