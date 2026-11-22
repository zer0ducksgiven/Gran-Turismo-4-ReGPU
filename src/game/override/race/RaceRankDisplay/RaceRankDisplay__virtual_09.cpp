extern "C" float AutomaticFader__update(char *, float);

/* port: the MIPS leaves f12 (the frame time) untouched for the callee; the decomp dropped it */
extern "C" float RaceRankDisplay__virtual_09(char *arg0, float t)
{
    return AutomaticFader__update(arg0 + 0x24, t);
}
