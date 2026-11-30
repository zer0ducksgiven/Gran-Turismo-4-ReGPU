// MIPS: `jal DynamicsConductor__issueCrashEvent_Exam` with a0-a3 and f12 (the crash strength) untouched.
// The decomp's 4-int draft dropped the float, so the exam crash check read a garbage strength.
extern "C" void DynamicsConductor__issueCrashEvent_Exam(void *self, void *car, int k, int a3, float f);

extern "C" void DynamicsConductorLicense__issueCrashEvent(void *gt4_a0, void *gt4_a1, int gt4_a2, int gt4_a3, float f)
{
    DynamicsConductor__issueCrashEvent_Exam(gt4_a0, gt4_a1, gt4_a2, gt4_a3, f);
}
