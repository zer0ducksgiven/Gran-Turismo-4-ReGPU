/* GT4 port: SGI STL's __adjust_heap for 8-byte values ({ car, distance }), written out under the name its callers use. The
   decomp has it as a template instance, whose name here is another: the callers got a stub that did nothing, and a race of
   more than 16 cars, whose drawing order is sorted with it, lost cars from the list. */
struct Pair8 { int a, b; };
typedef int (*Cmp)(const Pair8 &, const Pair8 &);

extern "C" void func_005F4760(Pair8 *first, int len, int top, Pair8 val, Cmp comp);

extern "C" void func_005F45E0(Pair8 *first, int hole, int len, Pair8 val, Cmp comp)
{
    const int top = hole;
    int child = 2 * hole + 2;

    while (child < len) {
        if (comp(first[child], first[child - 1]))
            --child;
        first[hole] = first[child];
        hole = child;
        child = 2 * (child + 1);
    }
    if (child == len) {
        first[hole] = first[child - 1];
        hole = child - 1;
    }
    func_005F4760(first, hole, top, val, comp);
}
