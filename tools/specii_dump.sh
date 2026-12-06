#!/bin/bash
# Symbolise the watchdog's thread dump in specii_run/gt4.log (the "kernel:" eip/stack lines and the
# runtime's last-syscall lines) against build/Release/gt4pc-specii.map. Usage: tools/specii_dump.sh [log]
LOG=${1:-specii_run/gt4.log}
cd "$(dirname "$0")/.."
awk '/stuck\?\): its threads follow/{f=1} f' "$LOG" | grep "kernel:   thread\|eip\|last syscalls" | head -80 | while read -r l; do
  case "$l" in
    *"kernel:   thread"*) echo "$l" | sed 's/.*kernel: *//';;
    *eip*) a=$(echo "$l" | sed 's/.*stack //'); echo "   $(py -3 tools/specii_addr2sym.py build/Release/gt4pc-specii.map $a | awk '{print $2}' | grep '^_f_\|gt4s_[a-z_]*$' | uniq | sed 's/^_f_//' | tr '\n' ' ')";;
    *"last syscalls"*) echo "   sys:${l##*last syscalls:}" | cut -c1-240;;
  esac
done
