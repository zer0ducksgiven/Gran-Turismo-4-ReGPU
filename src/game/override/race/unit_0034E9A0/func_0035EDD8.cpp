/* Same as the decomp file, but fptodp returns double (an x87 value on x86; the decomp's long long
 * prototype ignored st0 and leaked one x87 stack slot per call). The buffer holds doubles. */
extern "C" double fptodp(float f);
extern "C" int func_00556CA0(void);
extern "C" void func_00556E48(int a, double *buf);
extern "C" void func_0035EDD8(char *arg0) {
    double buf[6];
    buf[0] = fptodp(*(float *)(arg0 + 0x4));
    buf[1] = fptodp(*(float *)(arg0 + 0x0));
    buf[2] = fptodp(*(float *)(arg0 + 0x8));
    buf[3] = fptodp(*(float *)(arg0 + 0xC));
    buf[4] = fptodp(*(float *)(arg0 + 0x10));
    buf[5] = fptodp(*(float *)(arg0 + 0x14));
    func_00556E48(func_00556CA0(), buf);
}
