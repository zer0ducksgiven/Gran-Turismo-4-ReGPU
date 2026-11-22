extern float PaletteFlowAnimation__getColor(int, int, float);
/* port: the MIPS hands a0, a1 and f12 (the time) untouched to getColor; the decomp dropped f12 */
int PaletteFlowAnimation__getColori(int gt4_p0, int gt4_p1, float t) { return (int)(PaletteFlowAnimation__getColor(gt4_p0, gt4_p1, t) * 255.0f); }
