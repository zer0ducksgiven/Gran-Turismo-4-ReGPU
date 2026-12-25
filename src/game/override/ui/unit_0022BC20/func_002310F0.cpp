/* port: a page's fade (the window's +0x6D8, which the drawing thread draws) is replaced before the old one is let go of, not after. Letting go
   of the last reference deletes it, and freeing its memory can hand over to the drawing thread, which then drew a deleted fade and
   crashed: about one start in 150, as the opening movie's page came */
extern "C" void func_003285A8(void *obj);
extern "C" void func_003285F8(void *obj);

struct Ref {
    void *p;
    int pad[3];
    void assign(const Ref &o)
    {
        if (this != &o) {
            void *np = o.p;
            if (np)
                func_003285A8(np);
            void *was = p;
            p = np;
            if (was)
                func_003285F8(was);
        }
    }
};

struct Obj {
    char pad0[0x6D8];
    Ref ref;
};

extern "C" void func_0024C7D8(Ref *r, const int *value);
extern "C" void func_0024C808(Ref *r, int in_chrg);

extern "C" void func_002310F0(Obj *self, int value)
{
    Ref *r = &self->ref;
    struct { Ref v; char pad[64]; } tmp__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Ref &tmp = tmp__gt4buf.v;
    int v = value;
    func_0024C7D8(&tmp, &v);
    r->assign(tmp);
    func_0024C808(&tmp, 2);
}
