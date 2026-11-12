/* compiler: ee-gcc2.96-nsa-nosib */
/* next_start_code: byte-align, then step a byte at a time until the next 24 bits are 00 00 01.
   GT4 port: the host does the stepping on the IPU core (gt4_ipu_seek_start_code, src/hal/ipu.cpp)
   instead of two IPU commands per byte; the loop below finishes the search when the data on hand
   ran out first. */
extern void func_00562D20();
extern void func_00563298();
extern int func_00563200();
extern int gt4_ipu_seek_start_code(void);
void func_00563868(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3) {
    func_00562D20(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    if (gt4_ipu_seek_start_code())
        return;
    while (func_00563200(gt4_a0, gt4_a1, gt4_a2, gt4_a3) != 1)
        func_00563298(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
}
