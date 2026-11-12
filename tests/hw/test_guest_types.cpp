// Runtime test for src/hal/guest_types.h. Builds and runs as a 32-bit and as a 64-bit program:
//   32-bit: guest_ptr/guest_addr are the identity (today's port).
//   64-bit: the guest window is a host allocation at gt4_guest_base; the same guest structs, with
//           the same byte offsets, are read and written through it.
// Run by: py -3 tools/check_64bit.py --selftest
#define GT4_GUEST_TYPES_IMPLEMENTATION
#define GT4_GUEST_CHECKS
#include "../../src/hal/guest_types.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

static int g_fail, g_checks;
#define CHECK(c)                                                             \
    do                                                                       \
    {                                                                        \
        ++g_checks;                                                          \
        if (!(c))                                                            \
        {                                                                    \
            ++g_fail;                                                        \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);         \
        }                                                                    \
    } while (0)

// A guest layout the way the conventions want it: a list node with a typed pointer, a callback,
// an EE `long`, and a vtable pointer. 4+4+4+(pad 4)+8+4+(pad 4) = 32 bytes on EVERY host.
struct Node
{
    GPTR(Node) next;          // +0
    GPTR(gvtable_entry) vtbl; // +4
    GFNPTR(void (*)(int)) cb; // +8
    glong ticks;              // +16 (8-byte aligned, as on the EE)
    gs16 a;                   // +24
    gu8 b;                    // +26
};
GUEST_ASSERT_SIZE(Node, 32);
GUEST_ASSERT_OFFSET(Node, next, 0);
GUEST_ASSERT_OFFSET(Node, vtbl, 4);
GUEST_ASSERT_OFFSET(Node, cb, 8);
GUEST_ASSERT_OFFSET(Node, ticks, 16);
GUEST_ASSERT_OFFSET(Node, a, 24);
GUEST_ASSERT_OFFSET(Node, b, 26);

// What the same struct looks like when written with host types: the hazard the header removes.
struct NodeHostTypes
{
    NodeHostTypes* next;
    void* vtbl;
    void (*cb)(int);
    long long ticks;
    short a;
    unsigned char b;
};

int main()
{
    const bool host64 = sizeof(void*) == 8;
    std::printf("test_guest_types: host pointers are %u-bit, GT4_HOST64=%d, GT4_GUEST_IDENTITY=%d\n", unsigned(sizeof(void*) * 8),
        GT4_HOST64, GT4_GUEST_IDENTITY);
    CHECK(GT4_HOST64 == (host64 ? 1 : 0));

    // A stand-in guest window. `arena` plays guest RAM at guest addresses [lo, lo + size).
    const gu32 size = 1u << 16;
    // 64-byte aligned, like guest RAM: gu128 fields are 16-byte aligned and the compiler may use
    // aligned SSE stores on them (calloc alone only promises 8 on a 32-bit host).
    unsigned char* block = static_cast<unsigned char*>(std::calloc(size + 64, 1));
    CHECK(block != nullptr);
    unsigned char* arena = block + ((64 - (gt4_hostuptr(block) & 63)) & 63);
    CHECK((gt4_hostuptr(arena) & 63) == 0);
    gptr lo;
#if GT4_GUEST_IDENTITY
    lo = guest_addr(arena); // identity: the arena's own address is its guest address
    CHECK(static_cast<void*>(arena) == guest_ptr(lo));
    CHECK(gt4_hostuptr(lo) == gt4_hostuptr(arena));
#else
    lo = 0x00700000u; // any guest address; the base makes it land on the arena
    gt4_guest_base = gt4_hostuptr(arena) - lo;
    CHECK(guest_ptr(lo) == static_cast<void*>(arena));
#endif

    // NULL <-> 0 in both directions.
    CHECK(guest_ptr(0) == nullptr);
    CHECK(guest_addr(nullptr) == 0);
    CHECK(guest_addr_ok(nullptr));

    // Round trips across the window, including the last byte.
    for (gu32 off = 0; off < size; off += 4093)
    {
        void* h = guest_ptr(lo + off);
        CHECK(h == arena + off);
        CHECK(guest_addr(h) == lo + off);
        CHECK(guest_ptr_nn(lo + off) == h);
        CHECK(guest_addr_ok(h));
    }
    CHECK(guest_addr(arena + size - 1) == lo + size - 1);

    // A high guest address (scratchpad-like, bit 30 set; uncached-mirror-like, bit 29 set) must
    // not be sign-extended or truncated by the translation.
    {
        const gptr hi = 0x70000010u, mir = 0x20700000u;
        CHECK(guest_addr(guest_ptr_nn(hi)) == hi);
        CHECK(guest_addr(guest_ptr_nn(mir)) == mir);
        CHECK(gt4_hostuptr(guest_ptr_nn(hi)) - gt4_hostuptr(guest_ptr_nn(0x10u)) == 0x70000000u);
        const gptr top = 0xFFFFFFF0u;
        CHECK(gt4_hostuptr(guest_ptr_nn(top)) - gt4_hostuptr(guest_ptr_nn(0)) == gt4_hostuptr(0xFFFFFFF0u));
    }
#if !GT4_GUEST_IDENTITY
    {
        int on_host_stack = 0; // 64-bit: a host object far from the arena may have no guest address
        const bool inside = gt4_hostuptr(&on_host_stack) - gt4_guest_base <= 0xFFFFFFFFu;
        CHECK(guest_addr_ok(&on_host_stack) == (inside ? 1 : 0));
    }
#endif

    // Scalar accessors: little-endian, unaligned.
    guest_w32(lo + 1, 0x11223344u);
    CHECK(arena[1] == 0x44 && arena[2] == 0x33 && arena[3] == 0x22 && arena[4] == 0x11);
    CHECK(guest_r32(lo + 1) == 0x11223344u);
    CHECK(guest_r16(lo + 1) == 0x3344u);
    CHECK(guest_r8(lo + 4) == 0x11u);
    guest_w64(lo + 8, 0x0102030405060708ull);
    CHECK(guest_r64(lo + 8) == 0x0102030405060708ull);
    CHECK(guest_r32(lo + 12) == 0x01020304u);
    guest_wf32(lo + 16, 1.0f);
    CHECK(guest_r32(lo + 16) == 0x3F800000u);
    CHECK(guest_rf32(lo + 16) == 1.0f);
    guest_w16(lo + 20, 0xBEEF);
    guest_w8(lo + 22, 0x7F);
    CHECK(guest_r32(lo + 20) == 0x007FBEEFu);

    // Guest structs in the window: two nodes and a two-slot vtable, linked by guest addresses.
    std::memset(arena, 0, size);
    const gptr gA = lo + 0x100, gB = lo + 0x200, gVt = lo + 0x300;
    Node* A = static_cast<Node*>(guest_ptr(gA));
    Node* B = static_cast<Node*>(guest_ptr(gB));
    gvtable_entry* vt = static_cast<gvtable_entry*>(guest_ptr(gVt));
    A->next = B; // host pointer in, 32-bit guest address stored
    A->vtbl = vt;
    A->cb = 0x00123450u; // a PS2-style code address: stays a number
    A->ticks = 0x1122334455667788ll;
    A->a = -2;
    A->b = 0xAB;
    GPTR_SET(B->next, nullptr);
    vt[1].delta = -8;
    vt[1].index = 0;
    vt[1].fn = 0x00388000u;

    // The bytes are what a PS2 struct would hold: 32-bit addresses at the documented offsets.
    CHECK(guest_r32(gA + 0) == gB);
    CHECK(guest_r32(gA + 4) == gVt);
    CHECK(guest_r32(gA + 8) == 0x00123450u);
    CHECK(guest_r64(gA + 16) == 0x1122334455667788ull);
    CHECK(gs16(guest_r16(gA + 24)) == -2);
    CHECK(guest_r8(gA + 26) == 0xAB);
    CHECK(guest_r32(gB + 0) == 0);
    // vtable slot 1 as the original code reads it: lh delta,0(slot); lw fn,4(slot) (0038860C).
    CHECK(gs16(guest_r16(gVt + 8 + 0)) == -8);
    CHECK(guest_r32(gVt + 8 + 4) == 0x00388000u);

    // And they read back through the typed pointers.
    CHECK(A->next.get() == B);
    CHECK(A->next->next.get() == nullptr);
    CHECK(!A->next->next);
    CHECK(bool(A->next));
    CHECK(GPTR_GET(Node, A->next) == B);
    CHECK(A->vtbl[1].fn == 0x00388000u);
    CHECK((*A->vtbl.get()).delta == 0);
    CHECK(A->next == guest_ptr_t<Node>::from_addr(gB));
    CHECK(A->next != guest_ptr_t<Node>::from_host(A));
    CHECK(GPTR_ADDR(A->next) == gB);

    // gpmf: a plain function (index < 0) and a virtual one (index >= 0, vtoff in the low half of +4).
    gpmf* m = static_cast<gpmf*>(guest_ptr(lo + 0x400));
    m->delta = 4;
    m->index = -1;
    m->u.fn = 0x0055AD00u;
    CHECK(guest_r32(lo + 0x404) == 0x0055AD00u);
    CHECK(gs16(guest_r16(lo + 0x402)) == -1);
    m->index = 3;
    m->u.vtoff = 8;
    CHECK(guest_r16(lo + 0x404) == 8);

    // gu128 is one quadword.
    gu128* q = static_cast<gu128*>(guest_ptr(lo + 0x500));
    q->w[0] = 1, q->w[1] = 2, q->w[2] = 3, q->w[3] = 4;
    CHECK(q->d[0] == 0x0000000200000001ull && q->d[1] == 0x0000000400000003ull);
    CHECK(q->h[2] == 2 && q->b[12] == 4);

    // The hazard itself: host-typed mirrors of guest structs are only right by accident.
    std::printf("  sizeof(Node)=%u (guest types)   sizeof(NodeHostTypes)=%u (host types)\n", unsigned(sizeof(Node)),
        unsigned(sizeof(NodeHostTypes)));
    CHECK(sizeof(Node) == 32);
    CHECK(sizeof(NodeHostTypes) == (host64 ? 40u : 32u)); // right on a 32-bit host only because its pointers are 4 bytes
    CHECK(sizeof(glong) == 8);

    std::free(block);
    std::printf("test_guest_types: %d checks, %d failed -> %s\n", g_checks, g_fail, g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
