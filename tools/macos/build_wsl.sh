#!/bin/bash
# Build the Mac game objects in WSL on this PC (16 threads, about 3x the MacBook Air), send the objects that
# changed to the Mac, and link there. Run from Git Bash on the PC:
#   bash tools/macos/build_wsl.sh [build_game.py args...]      e.g. --force, --only race/
# Needs, in WSL: LLVM 23.1.7 (the Mac's version) in ~/llvm23 and the tree in ~/gt4mac (repo + winsdk),
# copied from the Mac once. Sources and tools are synced from this checkout (D:\GT4) first.
# Env: GT4_MAC (the Mac to send to: an ssh target, user@host; required), GT4_MAC_SEND=0 to stop after the WSL build,
# GT4_MAC_LINK=0 to send without linking.
set -e
MAC=${GT4_MAC:-}
here=$(cd "$(dirname "$0")/../.." && pwd)
quiet() { grep -v "post-quantum\|store now\|upgraded" || true; }

# 0. the host functions the game calls, all listed? (one that is missing links, but its call runs the mirror's copy of the host)
(cd "$here" && GT4_ARCH=x64 py -3 -c "
import sys
sys.path.insert(0, 'tools')
import port_link
gone = sorted(set(port_link.host_names()) - set(open('tools/macos/host_syms.txt').read().split()))
if gone:
    sys.exit('build_wsl: add to tools/macos/host_syms.txt: ' + ' '.join(gone))
")

(cd "$here" && py -3 tools/macos/check_pointers.py)

# 1. this checkout's tools and runtime sources into WSL (the game sources in build/game/src change rarely:
#    GT4_SYNC_GAME=1 sends them too)
items="tools/macos tools/port_build.py tools/port_link.py tools/host_toolchain.py tools/x64_obj.py tools/x64_slots.py tools/x64_varargs.py tools/x64_recomp.py src/game/runtime src/game/include"
[ "${GT4_SYNC_GAME:-0}" = 1 ] && items="$items build/game/src build/game/include build/game/variadic.json"
(cd "$here" && tar cf - --exclude='*.dylib' --exclude='*.so' $items) | wsl.exe -e bash -c 'cd ~/gt4mac/repo && rm -rf src/game/runtime src/game/include && tar xf - &&
    for o in build/game/macos/gen/rt_*.o; do n=${o##*/rt_}; [ -f src/game/runtime/${n%.o}.c ] || rm -fv $o; done' # (another branch's would be linked)

# 2. the address step as a Linux plug-in, rebuilt when its source changed
wsl.exe -e bash -c 'cd ~/gt4mac/repo/tools/macos/guestptr && L=~/llvm23/bin &&
  if [ ! -f GuestPtr.so ] || [ GuestPtr.cpp -nt GuestPtr.so ]; then
    $L/clang++ -std=c++17 -shared -fPIC -O1 $($L/llvm-config --cxxflags) GuestPtr.cpp -o GuestPtr.so && echo "guestptr: plug-in rebuilt"
  fi'

# 3. the game objects
stamp=/tmp/gt4_wsl_stamp
wsl.exe -e bash -c "touch $stamp && cd ~/gt4mac/repo && export GT4_LLVM=~/llvm23/bin GT4_WINSDK=~/gt4mac/winsdk &&
    python3 tools/macos/build_game.py $* 2>&1 | grep -v '^ *[0-9]*  ' && python3 tools/macos/build_game.py --runtime 2>&1 | tail -3"

# 4. what changed, to the Mac (objects only; the Mac keeps its own kept IR for the few files it rebuilds itself)
[ "${GT4_MAC_SEND:-1}" = 0 ] && exit 0
[ -n "$MAC" ] || { echo "build_wsl: set GT4_MAC to the Mac (user@host) to send the objects" >&2; exit 1; }
# (objects newer than the last send, so a build run with GT4_MAC_SEND=0 still goes over next time)
sent=/root/gt4mac/.sent
wsl.exe -e bash -c "[ -f $sent ] || touch -d '2000-01-01' $sent; touch $stamp.next"
n=$(wsl.exe -e bash -c "cd ~/gt4mac/repo && find build/game/macos/obj build/game/macos/gen -name '*.o' -newer $sent | wc -l" | tr -d '\r')
echo "sending $n objects to the Mac"
if [ "$n" != 0 ]; then
    set -o pipefail # (a dropped connection ends it here: what wasn't sent must not count as sent below)
    wsl.exe -e bash -c "cd ~/gt4mac/repo && find build/game/macos/obj build/game/macos/gen -name '*.o' -newer $sent -print0 | tar cf - --null -T - | gzip -3" |
        ssh -o BatchMode=yes "$MAC" 'cd ~/gt4test/repo && tar xzf -' 2>&1 | quiet
    set +o pipefail
fi
wsl.exe -e bash -c "mv $stamp.next $sent"
wsl.exe -e bash -c "cd ~/gt4mac/repo && cp build/game/macos/triage.json /tmp/ 2>/dev/null; true"

# 5. the link and the host on the Mac (quick). The Mac keeps its own plug-in in step with this one, for the few objects
#    the link rebuilds itself (link_mac.py localize_losers), dated as its source so the Mac doesn't find every object stale.
if [ "${GT4_MAC_LINK:-1}" != 0 ]; then
    (cd "$here" && tar cf - CMakeLists.txt src/hal src/host src/main.cpp src/platform src/game/runtime src/game/include tools/macos/*.py tools/macos/*.txt tools/macos/guestptr/GuestPtr.cpp) |
        ssh -o BatchMode=yes "$MAC" 'cd ~/gt4test/repo && tar xf - && export PATH=/opt/homebrew/bin:$PATH &&
            (cd tools/macos/guestptr && if [ ! -f GuestPtr.dylib ] || [ GuestPtr.cpp -nt GuestPtr.dylib ] || [ GuestPtr.dylib -nt GuestPtr.cpp ]; then L=/opt/homebrew/opt/llvm/bin;
               $L/clang++ -std=c++17 -shared -fPIC -O1 $($L/llvm-config --cxxflags) GuestPtr.cpp -o GuestPtr.dylib -undefined dynamic_lookup &&
               touch -r GuestPtr.cpp GuestPtr.dylib && echo "guestptr: Mac plug-in rebuilt"; fi);
            python3.12 tools/macos/link_game.py | tail -1;
            python3.12 tools/macos/build_host.py | head -1; python3.12 tools/macos/link_mac.py | tail -1' 2>&1 | quiet
fi
