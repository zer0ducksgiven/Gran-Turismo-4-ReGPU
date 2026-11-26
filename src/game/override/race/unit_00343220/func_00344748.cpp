struct Table { char pad[0xCBF8]; float value; };
struct A { int x0; Table *table; };
extern float func_003447F8(A *, float); // MIPS: a0 (this object) passes through to the callee
float func_00344748(A *a)
{
    return func_003447F8(a, a->table->value);
}
