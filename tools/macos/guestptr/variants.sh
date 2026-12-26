#!/bin/bash
# variants.sh: the test and benchmark with each pass variant
L=/opt/homebrew/opt/llvm/bin; cd ~/gt4test/pass
for v in "plain||" "sroa-first|function(sroa,instcombine<no-verify-fixpoint>,simplifycfg),|" "sroa+nullbase|function(sroa,instcombine,simplifycfg),|-guestptr-nullbase"; do
  IFS='|' read name pre opt <<< "$v"
  for f in ptrtest bench; do
    $L/clang --target=arm64_32-apple-watchos -O1 -Xclang -disable-llvm-passes -fno-strict-aliasing -fwrapv -S -emit-llvm $f.c -o $f.ll
    $L/opt -load-pass-plugin=./GuestPtr.dylib -passes="${pre}guestptr" -guestptr-host=host.txt $opt $f.ll -o $f.g.bc 2>&1 | grep -v "^guestptr: [0-9]"
    $L/opt -O2 $f.g.bc -o $f.g2.bc && $L/clang -c -O2 -w $f.g2.bc -o $f.g.o
  done
  clang -O2 -w host.c ptrtest.g.o -o test_guest && clang -O2 -w -DGUEST benchhost.c bench.g.o -o bench_guest
  echo "== $name: $(./test_guest | tr '\n' ' ' | cut -c1-200)"
  ./bench_guest
done
