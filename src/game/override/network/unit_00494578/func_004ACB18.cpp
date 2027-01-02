/* compiler: ee-gcc2.96-no-strict-aliasing */
/* Opens one of the disc's archives. f0: it is on the second layer, which starts at ec.
   GT4 port: some images have both layers' files in one file system. GT4L1.VOL is then beside GT4.VOL, and its layer starts
   at 0, which the disc's drive never says of a second layer. */
struct Self { char pad[0xEC]; int ec, f0; };
extern "C" void func_004B15B8();
extern "C" void func_004B1C70(Self *);
extern "C" int func_005487C0();
extern "C" int func_00549130(int, int, void *);
extern "C" void func_00577F80();
extern "C" int gt4_disc_films(void); /* src/hal/iop_cdvd.cpp */
extern int D_00617AA4;
extern "C" void func_004ACB18(Self *o) {
    int buf[4];
    if (o->f0) {
        func_004B15B8();
        while ((o->ec = func_005487C0()) <= 0 && gt4_disc_films() != 1) {
            while (func_00549130(D_00617AA4, 0, buf) == 0)
                func_00577F80();
        }
    }
    func_004B1C70(o);
}
