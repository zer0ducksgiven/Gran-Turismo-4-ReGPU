/* compiler: ee-gcc2.96-no-strict-aliasing */
/* hThread::execute0(unsigned): the Adhoc interpreter's dispatch loop. The thread keeps the
   addresses of four labels of this function (pop one frame, unwind to a catching frame, finish,
   next instruction); each instruction's execute() leaves one of them in `target`. */
extern "C" char mMethodDefine__vtable[];
struct hThread;
struct Frame {
public:
    void *gt4_vptr; /* GT4 port: gcc 2.9 virtual table pointer */
};
struct Op {
public:
    int pad;
    void *gt4_vptr; /* GT4 port: gcc 2.9 virtual table pointer */
};
struct FrameStack {
    int pad;
    Frame **start;
    Frame **finish;
    Frame **end_of_storage;
    Frame **begin() { return start; }
    Frame **end() { return finish; }
    unsigned size() { return end() - begin(); }
    Frame *back() { return *(end() - 1); }
    void pop_back() { --finish; }
};
struct RefCounter;
extern "C" void RefCounter__retain(RefCounter *);
extern "C" void RefCounter__release(RefCounter *);
struct Ref {
    RefCounter *p;
    Ref &operator=(const Ref &o) {
        if (this != &o) {
            RefCounter *q = o.p;
            if (q) RefCounter__retain(q);
            if (p) RefCounter__release(p);
            p = q;
        }
        return *this;
    }
};
struct ValueStack {
    char pad[0x14];
    Ref *base;
    char pad18[8];
    int sp;
    void push(const Ref &v) { base[sp] = v; ++sp; }
};
struct hThread {
    char pad[0x10];
    FrameStack frames;
    char pad20[8];
    Op **pc;
    ValueStack *values;
    Ref value;
    int state;
    void *labels[4];
    void *target;
    int execute0(unsigned depth) __asm__("_func_00321428");
    void popFrame() {
        Frame *f = frames.back();
        ((void (*)(void *, hThread *))(*(void *const *)(((const char *)(f)->gt4_vptr + 24) + 4)))((char *)(f) + *(const short *)((const char *)(f)->gt4_vptr + 24), this);
        ((void (*)(void *, int))(*(void *const *)(((const char *)(f)->gt4_vptr + 8) + 4)))((char *)(f) + *(const short *)((const char *)(f)->gt4_vptr + 8), 3);
        frames.pop_back();
    }
};
int hThread::execute0(unsigned depth) {
    if (depth < frames.size()) {
        Op **p;
        Op *op;
        void *t;
        /* GT4 port: the labels are constants of this function, but a thread copied from another
           carries `target` without them, so set them on every entry */
        {
            labels[0] = &&pop_one;
            labels[1] = &&pop_many;
            labels[2] = &&finish;
            labels[3] = &&next;
        }
        state = 3;
        void **resume = &labels[3];
        target = *resume;
        while (1) {
            p = pc;
            op = *p;
        next:
            pc = p + 1;
            ((void (*)(void *, hThread *))(*(void *const *)(((const char *)(op)->gt4_vptr + 72) + 4)))((char *)(op) + *(const short *)((const char *)(op)->gt4_vptr + 72), this);
            t = target;
            p = pc;
            op = *p;
            goto *t;
        pop_one:
            popFrame();
            if (!(depth < frames.size())) break;
            state = 3;
            target = *resume;
            continue;
        pop_many:
            {
                int c = ((int (*)(void *))(*(void *const *)(((const char *)(frames.back())->gt4_vptr + 16) + 4)))((char *)(frames.back()) + *(const short *)((const char *)(frames.back())->gt4_vptr + 16));
                if (c) {
                    do {
                        popFrame();
                        if (!(depth < frames.size())) break;
                        c = ((int (*)(void *))(*(void *const *)(((const char *)(frames.back())->gt4_vptr + 16) + 4)))((char *)(frames.back()) + *(const short *)((const char *)(frames.back())->gt4_vptr + 16));
                    } while (c);
                }
                if (!c) {
                    popFrame();
                    values->push(value);
                }
            }
            if (!(depth < frames.size())) break;
            state = 3;
            target = *resume;
        }
    }
finish:
    return state;
}
