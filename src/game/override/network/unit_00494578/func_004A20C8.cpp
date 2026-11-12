/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: the decomp's version also polls VIF1_STAT, VU1's status (cfc2 $vi29, VU0 macro
 * mode) and GIF_STAT, resetting each that stays busy. Natively the DMA thread completes VIF1 and
 * the GIF synchronously with their channels and VU1 programs do not run on the EE, so once both
 * channels are done all three are idle: only the channel waits remain. */
typedef int s32;

extern "C" s32 func_004A0F68(s32 ch, int, int);

/* Waits for VIF1, VU1 and the GIF to go idle. */
extern "C" void func_004A20C8(int gt4_a0, int gt4_a1, int gt4_a2) {
    func_004A0F68(1, 0, gt4_a2);
    func_004A0F68(2, 0, 0);
}
