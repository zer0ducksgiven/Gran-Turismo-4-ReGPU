# GuestPtr prototype (macOS phase 2)

An LLVM pass that lets game code written for 32-bit pointers run as native arm64 with the game's
memory in a 4 GB window at any address. See docs/MACOS-PLAN.md, "Phase 2 result".

On the Mac (Homebrew LLVM 23):

    L=/opt/homebrew/opt/llvm/bin
    $L/clang++ -std=c++17 -shared -fPIC -O1 $($L/llvm-config --cxxflags) GuestPtr.cpp -o GuestPtr.dylib -undefined dynamic_lookup
    echo "gmalloc qsort printf memcpy" | tr ' ' '\n' > host.txt
    bash variants.sh      # ptrtest.c + bench.c through each variant
    bash games.sh         # real game files (needs game.tar: build/game/include + sources)

- `lowmem.c`: native arm64 can't map anything below 4 GB (MAP_FIXED refused; a smaller
  __PAGEZERO gets the process killed).
- `remap.c`: the program's own image mirrored into the window with mach_vm_remap; writes and
  calls through the mirror work.
- `ptrtest.c` + `host.c`: game-style code (pointer fields, lists, qsort with a game comparator,
  function/string tables in initialised data, pointer<->int casts, a local's address in a struct,
  PS2 records at 0x00600000). `host64.c` builds the same code plainly for comparison.
- `bench.c` + `benchhost.c`: pointer chasing, guest vs plain 64-bit.
