extern float D_006238AC;

struct Obj {
    char pad[8];
    float m8;
    char vC[1];
};

extern "C" float func_00455000(float x); // MIPS: only f12 read; a0 (o->vC) is not an argument

extern "C" int func_00455040(Obj *o) {
    float d = func_00455000(o->m8);
    float limit = D_006238AC;
    int level = 0;
    if (!(limit < d)) {
        level = 1;
        if (!(limit * 0.5f < d)) {
            level = 2;
            if (!(limit * 0.25f < d))
                level = 3;
        }
    }
    return level;
}
