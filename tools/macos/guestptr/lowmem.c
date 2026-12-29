#include <stdio.h>
#include <stdint.h>
#include <sys/mman.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
int main(void) {
    const uintptr_t want[] = {0x10000, 0x600000, 0x10000000, 0x70000000, 0xF0000000, 0x100000000ull, 0x200000000ull};
    const struct segment_command_64* pz = getsegbyname("__PAGEZERO");
    printf("__PAGEZERO size 0x%llx\n", pz ? (unsigned long long)pz->vmsize : 0ull);
    for (unsigned i = 0; i < sizeof want / sizeof *want; i++) {
        void* p = mmap((void*)want[i], 0x100000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
        printf("MAP_FIXED at 0x%09llx: %s\n", (unsigned long long)want[i], p == MAP_FAILED ? "refused" : "ok");
        void* q = mmap((void*)want[i], 0x100000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        printf("   hint only: got %p\n", q);
    }
    return 0;
}
