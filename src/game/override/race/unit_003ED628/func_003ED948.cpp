extern "C" int D_00621F74;
extern "C" void *func_00578CB0(int addr);
extern "C" void func_003ED6B8(void *p, int addr);

/* GT4 port: 0x96000 in a race and 0xB4000 in the menus, or what the biggest car of a mod needs (src/hal/mod_cars.cpp) */
extern "C" int gt4_car_room(int menu);
/* GT4 port: two units more than the cars: a car whose roof is always down (Caterham, Prowler, Spec II's MX-5) takes a second
   one for its open model (RaceCarModel__virtual_12), and the pool ran out under it (a null free list, func_004638D8) */
extern "C" void func_003ED948(int slot) {
    int addr = (slot + 2) * gt4_car_room(0) + 0x100;
    D_00621F74 = slot;
    func_003ED6B8(func_00578CB0(addr), addr);
}
