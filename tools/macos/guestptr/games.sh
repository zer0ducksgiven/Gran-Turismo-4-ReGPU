#!/bin/bash
# games.sh: real game files through arm64_32 IR -> GuestPtr -> arm64 objects; compare code size with plain arm64_32
L=/opt/homebrew/opt/llvm/bin; cd ~/gt4test/pass; mkdir -p g; tar xf game.tar -C g; cd g
I=$PWD/include
F="-O2 -g0 -w -nostdlibinc -fno-strict-aliasing -fwrapv -fno-exceptions -fno-rtti -Xclang -fwchar-type=int -Xclang -fsigned-wchar -Dwcslen=gt4rt_wcslen -Dsqrtf=gt4rt_sqrtf -Dmalloc=gt4libc_malloc -Dfree=gt4libc_free -Dcalloc=gt4libc_calloc -Drealloc=gt4libc_realloc -Dabort=gt4libc_abort -Dmemcpy=gt4libc_memcpy -Dmemmove=gt4libc_memmove -Dmemset=gt4libc_memset -Dstrlen=gt4libc_strlen -Dputc=gt4libc_putc -fno-builtin-wcslen -fno-math-errno -fno-strict-return -fno-delete-null-pointer-checks -include $I/gt4port_prelude.h -I$I -I$I/stl -I$I/shim"
for f in $(find src -name "*.c*" | sort); do
  case $f in *.cpp) X="-x c++ -std=gnu++14 -fno-threadsafe-statics";; *) X="-x c -std=gnu89";; esac
  b=out/$(basename $f .${f##*.}); mkdir -p out
  if ! $L/clang --target=arm64_32-apple-watchos $F $X -Xclang -disable-llvm-passes -S -emit-llvm $f -o $b.ll 2> $b.err; then echo "FRONTEND $f: $(grep -m1 error: $b.err)"; continue; fi
  msg=$($L/opt -load-pass-plugin=../GuestPtr.dylib -passes="function(sroa,instcombine<no-verify-fixpoint>,simplifycfg),guestptr" -guestptr-nullbase $b.ll -o $b.g.bc 2>&1) || { echo "PASS $f: $msg" | head -3; continue; }
  $L/opt -O2 $b.g.bc -o $b.g2.bc 2>&1 | head -2
  $L/llc -O2 -filetype=obj $b.g2.bc -o $b.g.o 2>&1 | head -2 || true
  $L/opt -O2 $b.ll -o $b.p.bc && $L/llc -O2 -filetype=obj $b.p.bc -o $b.p.o 2>/dev/null
  gs=$(size $b.g.o 2>/dev/null | awk 'NR==2{print $1}'); ps=$(size $b.p.o 2>/dev/null | awk 'NR==2{print $1}')
  echo "$f: $(echo $msg | sed 's/guestptr: //') | code $gs vs arm64_32 $ps"
done
