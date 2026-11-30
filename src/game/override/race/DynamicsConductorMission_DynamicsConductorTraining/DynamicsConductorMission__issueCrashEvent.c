/* MIPS: tail call `j DynamicsConductor__issueCrashEvent` with a0-a3 and f12 (the crash strength) untouched.
 * The decomp's 4-int draft dropped the float. */
extern void DynamicsConductor__issueCrashEvent(void *self, void *car, int k, unsigned a3, float f);

void DynamicsConductorMission__issueCrashEvent(void *gt4_p0, void *gt4_p1, int gt4_p2, int gt4_p3, float f)
{
    DynamicsConductor__issueCrashEvent(gt4_p0, gt4_p1, gt4_p2, gt4_p3, f);
}
