typedef int s32;

extern "C" float func_0033B438(s32 arg0, s32 arg1, float t); // MIPS: tail call, f12 (t) passes through

extern "C" float func_0033B498(s32 arg0, float t) { // MIPS: t arrives in f12, like func_0033B4B0
    return func_0033B438(arg0, 0, t);
}
