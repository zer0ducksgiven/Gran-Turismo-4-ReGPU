/* The VU0 microprograms the 2D/sprite code starts with vcallms, translated from the game's VU0
 * micro image (0xA80 bytes at EE 0x006D3280, uploaded to micro address 0 by func_004A12B8;
 * disassembly: tools/vudis.py, build/vu0_programs.txt). They work on the VU0 registers kept in
 * gt4_vu0_vf (vu_natives.c); vf00 is (0,0,0,1). ftoi results are stored as int bit patterns in
 * the float slots, as on the VU. */
typedef union { float f; int i; } V;

extern float gt4_vu0_vf[32][4];
#define VF gt4_vu0_vf

static void SetI(float *r, int lane, int v) { ((V *)r)[lane].i = v; }

/* vf = M(vf16..vf19) * (vf.xyz, 1) */
static void Xform(float *v)
{
    float o[4];
    for (int j = 0; j < 4; j++)
        o[j] = VF[16][j] * v[0] + VF[17][j] * v[1] + VF[18][j] * v[2] + VF[19][j];
    for (int j = 0; j < 4; j++)
        v[j] = o[j];
}

/* The EE and VUs have no NaN or infinity: exponent 255 is just a large number, and the game uses
 * 0x7FFFFFFF as "the largest float" (the clamp row the context defaults load from 0x006AF790).
 * On x86 that pattern is NaN, so operands are read the EE way: exponent 255 -> +-FLT_MAX. */
static float Ee(float f)
{
    V u;
    u.f = f;
    if ((u.i & 0x7F800000) == 0x7F800000)
        u.i = (u.i & 0x80000000) | 0x7F7FFFFF;
    return u.f;
}

/* the shared tail: clamp to vf22, perspective divide by q, then v*vf20 + vf21 */
static void Project(float *v, float q)
{
    for (int j = 0; j < 4; j++) {
        const float lim = Ee(VF[22][j]);
        float t = v[j] < lim ? v[j] : lim;
        v[j] = VF[21][j] + t * q * VF[20][j];
    }
}

static float Recip(float w) { return w != 0.0f ? 1.0f / w : 0.0f; }

/* 0x678: one vertex vf01 (position) with colour vf03 and STQ vf02 */
void gt4_vu0_prog678(void)
{
    float *v = VF[1], *st = VF[2], *c = VF[3];
    Xform(v);
    const float q = Recip(v[3]);           /* div Q, vf00w, vf01w (before the clamp) */
    st[2] = 1.0f;                          /* addw.z vf02, vf00, vf00w */
    for (int j = 0; j < 4; j++) {
        float t = c[j] > 0.0f ? c[j] : 0.0f;
        t = t < 1.0f ? t : 1.0f;
        c[j] = t * VF[15][j];
        st[j] *= q;
    }
    Project(v, q);
    for (int j = 0; j < 4; j++)
        SetI(c, j, (int)c[j]);
    for (int j = 0; j < 4; j++)
        SetI(v, j, (int)(v[j] * 16.0f));
}

/* 0x700: four vertices vf01..vf04; xy to 12.4 fixed point, zw to integers */
void gt4_vu0_prog700(void)
{
    for (int i = 1; i <= 4; i++) {
        float *v = VF[i];
        Xform(v);
        const float q = Recip(v[3]);
        Project(v, q);
        const float x = v[0], y = v[1], z = v[2], w = v[3];
        SetI(v, 0, (int)(x * 16.0f));
        SetI(v, 1, (int)(y * 16.0f));
        SetI(v, 2, (int)z);
        SetI(v, 3, (int)w);
    }
}

/* 0x858: vf24..vf27 = (vf24..vf27 rows) * (vf01..vf04), then rows 0..2 scaled by vf05.xyz */
void gt4_vu0_prog858(void)
{
    for (int r = 24; r <= 27; r++) {
        float o[4];
        for (int j = 0; j < 4; j++)
            o[j] = VF[1][j] * VF[r][0] + VF[2][j] * VF[r][1] + VF[3][j] * VF[r][2] + VF[4][j] * VF[r][3];
        for (int j = 0; j < 4; j++)
            VF[r][j] = o[j];
    }
    for (int j = 0; j < 4; j++) {
        VF[24][j] *= VF[5][0];
        VF[25][j] *= VF[5][1];
        VF[26][j] *= VF[5][2];
    }
}
