/* compiler: ee-gcc2.9-991111 */
typedef unsigned long long u64;
struct Comp {
    struct Comp *next;
    char pad0[0xC];
    u64 a;
    u64 b;
    u64 c;
};
struct Timers {
    char pad[0x18];
    struct Comp *head;
    int flag;
};
extern struct Timers D_006592F0;
extern void func_005B7B98(unsigned);
extern void func_005B7BA8(int);

void func_005B7F08(u64 now, int unused0)
{
    struct Timers *t = &D_006592F0;
    struct Comp *c;
    u64 best, v;
    unsigned mode;
    c = t->head;
    if (t->flag >= 0)
        return;
    mode = *(volatile unsigned *)0x10001010;
    if (c == 0) {
        func_005B7BA8(0);
        func_005B7B98(mode & 0xFFFFF7FFU);
        return;
    }
    best = c->c + c->a - c->b;
    c = c->next;
    if (c != 0) {
        v = c->c + c->a - c->b;
        if (v < best + 0x7333) {
            best = v;
            for (;;) {
            c = c->next;
            if (!c) goto done;
            v = c->c + c->a - c->b;
            if (v >= best + 0x7333) goto done;
            best = v;
            }
        }
    }
done:
    if ((long long)(best - now) < 0x7333) {
        func_005B7BA8(*(volatile int *)0x10001000 + (int)(0x7333ULL >> ((mode & 3) * 4)));
        func_005B7B98(mode & 0xFFFFF7FFU);
        return;
    }
    func_005B7B98(mode & 0xFFFFF7FFU);
    func_005B7BA8((int)(best >> ((mode & 3) * 4)));
}
