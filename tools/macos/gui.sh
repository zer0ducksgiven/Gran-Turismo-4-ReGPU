#!/bin/bash
# gui.sh NAME SECS [VAR=VALUE ...]: run.sh inside the logged-in desktop session (launchd gui domain), wait for it
L=gt4test.run; P=~/gt4test/$L.plist; U=$(id -u)
ARGS=""; for a in /bin/bash "$HOME/gt4test/run.sh" "$@"; do ARGS="$ARGS<string>$a</string>"; done
cat > $P <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>Label</key><string>$L</string>
<key>ProgramArguments</key><array>$ARGS</array>
<key>RunAtLoad</key><true/><key>LimitLoadToSessionType</key><string>Aqua</string>
<key>StandardOutPath</key><string>$HOME/gt4test/launchd.out</string><key>StandardErrorPath</key><string>$HOME/gt4test/launchd.out</string>
</dict></plist>
PL
launchctl bootout gui/$U/$L 2>/dev/null
rm -f ~/gt4test/runs/$1/wine.out
launchctl bootstrap gui/$U $P || exit 1
for i in $(seq 1 $(( $2 + 180 ))); do grep -q "^exit" ~/gt4test/runs/$1/wine.out 2>/dev/null && break; sleep 1; done
launchctl bootout gui/$U/$L 2>/dev/null
tail -1 ~/gt4test/runs/$1/wine.out
