struct RaceCarModelLayout {
    char pad0[0x18];
    char car_model[0x5C8];
};

extern "C" void func_00451998(void *arg0, int model);
extern "C" int gt4_cabin_mirror_model(int model, int own); /* port: src/hal/mirrors.h */
extern "C" int gt4_cockpit_own(char *model);               /* port: runtime/cockpit.c */

/* Which of the body's models is drawn (2 in the mirror and the wet road's reflections). port: finer ones for the
   cockpit view's mirrors */
extern "C" void RaceCarModel__virtual_07(RaceCarModelLayout *arg0, int model) {
    func_00451998(arg0->car_model, gt4_cabin_mirror_model(model, gt4_cockpit_own((char *)arg0)));
}
