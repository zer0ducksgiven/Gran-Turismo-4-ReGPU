struct Table { char pad[0xCBF8]; float value; };
struct A { int x0; Table *table; };
extern float func_00344828(A *, float); // MIPS: a0 (this object) passes through to the callee
float func_00344770(A *a)
{
    return func_00344828(a, a->table->value);
}
