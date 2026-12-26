#include <stdio.h>
#include <stdint.h>
#include <sys/mman.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
int g = 5;
__attribute__((noinline)) int twice(int x) { return 2 * x + g; }
int main(void) {
    uintptr_t img = (uintptr_t)&_mh_execute_header;
    unsigned long sz = 0; getsegmentdata(&_mh_execute_header, "__LINKEDIT", &sz);
    uintptr_t end = (uintptr_t)getsegmentdata(&_mh_execute_header, "__LINKEDIT", &sz) + sz;
    /* the window: 4 GB + room, reserved anywhere */
    void* w = mmap(0, 0x140000000ull, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    uintptr_t base = ((uintptr_t)w + 0xFFFF) & ~0xFFFFull, alias = base + 0x60000000ull;
    mach_vm_address_t a = alias;
    vm_prot_t cur, max;
    kern_return_t kr = mach_vm_remap(mach_task_self(), &a, end - img, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE,
                                     mach_task_self(), img, FALSE, &cur, &max, VM_INHERIT_NONE);
    printf("image %#lx..%#lx, window %#lx, remap at %#llx: kr %d cur %d max %d\n", img, end, base, (unsigned long long)a, kr, cur, max);
    if (kr) return 1;
    intptr_t d = alias - img;
    int* ga = (int*)((uintptr_t)&g + d);
    *ga = 7;
    printf("write through alias: g = %d (want 7)\n", g);
    void* ram = mmap((void*)(base + 0x00600000), 0x2000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
    printf("guest RAM at %p: %s\n", (void*)(base + 0x00600000), ram == MAP_FAILED ? "refused" : "ok");
    fflush(stdout);
    int (*f)(int) = (int (*)(int))((uintptr_t)&twice + d);
    printf("call through alias: %d (want 27)\n", f(10));
    return 0;
}
