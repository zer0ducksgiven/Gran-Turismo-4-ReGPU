/* Host side for the GuestPtr test: the window, the mirror, guest memory, a game thread */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <sys/mman.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
void* gt4_guest_base;
int64_t gt4_mirror_delta;
static uint8_t* heap;
void* gmalloc(uint32_t n) { void* p = heap; heap += (n + 15) & ~15u; return p; }
int game_main(void);
int main2(void);
int disc_walk(void);
int bench_walk(int);
static void* run(void* arg) { (void)arg; int r = game_main(); printf("hash %08x\n", (unsigned)r); disc_walk(); return 0; }
int main(void)
{ setvbuf(stdout, 0, _IONBF, 0); return main2(); }
int main2(void)
{
    unsigned long sz = 0;
    uintptr_t img = (uintptr_t)&_mh_execute_header;
    uintptr_t end = (uintptr_t)getsegmentdata(&_mh_execute_header, "__LINKEDIT", &sz) + sz;
    void* w = mmap(0, 0x140000000ull, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    uintptr_t base = ((uintptr_t)w + 0xFFFF) & ~0xFFFFull;
    mach_vm_address_t a = base + 0x60000000ull;
    vm_prot_t cur, max;
    if (mach_vm_remap(mach_task_self(), &a, end - img, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE, mach_task_self(), img, FALSE, &cur, &max, VM_INHERIT_NONE)) return 1;
    gt4_guest_base = (void*)base;
    gt4_mirror_delta = (int64_t)(a - img);
    /* guest RAM at 0x00600000 (32 MB) */
    if (mmap((void*)(base + 0x00600000), 0x2000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) == MAP_FAILED) return 2;
    /* the "disc" data: records with 4-byte next offsets */
    uint32_t* rec = (uint32_t*)(base + 0x00600000);
    for (int i = 0; i < 10; i++) { rec[2 * i] = i * 11; rec[2 * i + 1] = i < 9 ? 0x00600000 + 8 * (i + 1) : 0; }
    heap = (uint8_t*)(base + 0x01000000);
    /* a game thread whose stack is in the window */
    pthread_attr_t at; pthread_attr_init(&at);
    pthread_attr_setstack(&at, (void*)(base + 0x02000000), 0x100000);
    pthread_t t; pthread_create(&t, &at, run, 0); pthread_join(t, 0);
    return 0;
}
