// The log of a GPU page fault says what was at its address (host/gpu_fault.h)
#include "host/gpu_fault.h"
#include <cassert>
struct Node
{
    const char* ObjectNameA;
    const wchar_t* ObjectNameW;
    int AllocationType;
    const Node* pNext;
};
int main()
{
    assert(AllocationsText<Node>(nullptr).empty());
    const Node z{ nullptr, L"a Z buffer", 34, nullptr }, none{ nullptr, nullptr, 25, &z }, heap{ nullptr, L"a target's own heap", 25, &none }, again{ nullptr, L"a target's own heap", 25, &heap };
    assert(AllocationsText(&again) == "2 x a target's own heap (type 25), 1 x a Z buffer (type 34), 1 x unnamed (type 25)");
    assert(AllocationsText(&again, 1) == "2 x a target's own heap (type 25), and 2 kinds more");
    // (a driver's own name; letters a log can't show)
    const Node odd{ nullptr, L"caf\u00e9", 34, nullptr }, plain{ "swap chain", nullptr, 34, &odd };
    assert(AllocationsText(&plain) == "1 x caf? (type 34), 1 x swap chain (type 34)");
}
