#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <pthread.h>
#include <sys/mman.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
void* gt4_guest_base; int64_t gt4_mirror_delta;
static uint8_t* heap;
#ifdef GUEST
void* gmalloc(uint32_t n) { void* p = heap; heap += (n + 15) & ~15u; return p; }
#else
void* gmalloc(uint32_t n) { return calloc(1, n); }
#endif
void bench_setup(int); int bench_walk(int);
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void* run(void* a) {
    (void)a;
    for (int size = 1000; size <= 1000000; size *= 1000) {
        bench_setup(size);
        int rounds = 200000000 / size;
        double best = 1e9; int r = 0;
        for (int k = 0; k < 5; k++) { double t = now(); r = bench_walk(rounds); t = now() - t; if (t < best) best = t; }
        printf("%7d nodes: %.2f ns a node (result %d)\n", size, best * 1e9 / (double)(rounds) / size, r);
    }
    return 0;
}
int main(void) {
#ifdef GUEST
    unsigned long sz = 0;
    uintptr_t img = (uintptr_t)&_mh_execute_header, end = (uintptr_t)getsegmentdata(&_mh_execute_header, "__LINKEDIT", &sz) + sz;
    void* w = mmap(0, 0x140000000ull, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    uintptr_t base = ((uintptr_t)w + 0xFFFF) & ~0xFFFFull;
    mach_vm_address_t a = base + 0x60000000ull; vm_prot_t cur, max;
    if (mach_vm_remap(mach_task_self(), &a, end - img, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE, mach_task_self(), img, FALSE, &cur, &max, VM_INHERIT_NONE)) return 1;
    gt4_guest_base = (void*)base; gt4_mirror_delta = (int64_t)(a - img);
    mmap((void*)(base + 0x01000000), 0x10000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
    heap = (uint8_t*)(base + 0x01000000);
#endif
    run(0);
    return 0;
}
