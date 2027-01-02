/* compiler: ee-gcc2.96-no-strict-aliasing */
/* Mounts the disc's two archives, GT4.VOL and, on the second layer, GT4L1.VOL (the films).
   GT4 port: an image of the first layer alone has no GT4L1.VOL, and func_004ACB18 waited for it for ever. It is left out of
   the archives then, and a film is a file that isn't there (func_0054E290). */
struct NodeA { NodeA *next; void *item; };
struct NodeB { void *item; int pad; NodeB *next; };
extern volatile int D_00631878;
extern NodeA *D_006318BC;
extern NodeB *D_006318B0;
extern char D_00617BB0[]; /* GT4L1.VOL's (func_00100D10) */
extern "C" void func_004ACD88(void *);
extern "C" void func_004AD750(void *);
extern "C" void func_004B0708();
extern "C" void func_00577F80();
extern "C" int gt4_disc_films(void); /* src/hal/iop_cdvd.cpp */
extern "C" void func_004ACC68() {
    if (D_00631878 != 0) {
        return func_00577F80();
    }
    func_004B0708();
    NodeA *a = D_006318BC;
    while (a != 0) {
        if (a->item != D_00617BB0 || gt4_disc_films())
            func_004ACD88(a->item);
        a = a->next;
    }
    NodeB *b = D_006318B0;
    while (b != 0) {
        func_004AD750(b->item);
        b = b->next;
    }
    D_00631878 = 1;
}
