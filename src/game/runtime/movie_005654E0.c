// func_005654E0 (libstream): rebuilds the two result slots at +0x4C of a stream object from its node
// list at +0. Mode 0 (+0x48) stores each node's id at slot[id]; mode 1 picks the slot from bits 56/57
// of the node's 64-bit flags at +0x10. Results start at -1, and both "updated" flags at +0x54 are set.
#include <stdint.h>

typedef struct Node {
    char pad0[8];
    int32_t id;
    char pad1[4];
    uint64_t flags;
    struct Node *next;
} Node;

int64_t func_005654D8(int32_t arg0, int64_t arg1);

int stream_rebuild_slots(uint8_t *o) __asm__("_func_005654E0");
int stream_rebuild_slots(uint8_t *o)
{
    int32_t *result = (int32_t *)(o + 0x4C);
    int32_t *flag = (int32_t *)(o + 0x54);
    Node *head = *(Node **)o;
    Node *n;
    int mode;

    result[1] = -1;
    result[0] = -1;
    for (n = head; n; n = n->next) // walk with no effect, kept from the EE code
        ;
    mode = *(int32_t *)(o + 0x48);
    if (mode == 0) {
        for (n = head; n; n = n->next)
            result[n->id] = n->id;
    } else if (mode == 1) {
        for (n = head; n; n = n->next) {
            uint64_t f = n->flags & (3ull << 56);
            if (f == (2ull << 56))
                result[(int32_t)func_005654D8((int32_t)(uintptr_t)result, 0)] = n->id;
            if (f == (1ull << 56))
                result[(int32_t)func_005654D8((int32_t)(uintptr_t)result, 1)] = n->id;
        }
    }
    flag[1] = 1;
    flag[0] = 1;
    return 1;
}
