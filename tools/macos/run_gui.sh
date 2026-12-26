#!/bin/bash
# run_gui.sh SECS [VAR=VALUE ...]: start ~/gt4test/mac1/gt4pc in the logged-in desktop session (a launchd job in
# the gui domain; a program started from plain SSH cannot open a window), wait up to SECS + 60 s for it to end,
# then stop it. Its stdout/stderr go to mac1/out.txt / err.txt, its log to mac1/gt4.log.
SECS=$1; shift
L=gt4test.native; P=~/gt4test/$L.plist; U=$(id -u); D=~/gt4test/mac1
ENV=""; for a in "$@"; do ENV="$ENV export $a;"; done
cat > $D/run_native.sh <<SH
#!/bin/bash
cd $D
$ENV
export GT4_RUN_SECONDS=$SECS GT4_LOG_SYNC=1
./gt4pc --boot ../gt4.iso > out.txt 2> err.txt
echo "exit \$?" >> out.txt
SH
cat > $P <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>Label</key><string>$L</string>
<key>ProgramArguments</key><array><string>/bin/bash</string><string>$D/run_native.sh</string></array>
<key>RunAtLoad</key><true/><key>LimitLoadToSessionType</key><string>Aqua</string>
</dict></plist>
PL
launchctl bootout gui/$U/$L 2>/dev/null
rm -f $D/out.txt $D/err.txt $D/gt4.log
# a fresh copy of the build (removed first: copying over a signed binary in place leaves the kernel's cached
# signature of the old one, and it is killed at once with SIGKILL)
rm -f $D/gt4pc && cp ~/gt4test/repo/build/host_macos/gt4pc $D/gt4pc
launchctl bootstrap gui/$U $P || exit 1
for i in $(seq 1 $(( SECS + 60 ))); do grep -q "^exit" $D/out.txt 2>/dev/null && break; sleep 1; done
pkill -9 -f "$D/gt4pc|./gt4pc --boot" 2>/dev/null
launchctl bootout gui/$U/$L 2>/dev/null
tail -1 $D/out.txt
