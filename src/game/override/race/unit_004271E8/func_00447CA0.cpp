extern "C" const char *func_00443E60(void *table, long long);
extern "C" char *func_005A609C(char *dst, const char *src); /* strcpy */
extern "C" char D_006235A8[];

/* GT4 port: the id is a 64-bit DB id; its high word picks the table (func_00443E60), so an int id
 * looked every label up in table 0 and race labels (the Championship's) came back empty. */
extern "C" int func_00447CA0(long long id, char *out)
{
    const char *s = func_00443E60(D_006235A8, id);
    if (s) {
        func_005A609C(out, s);
        return 1;
    }
    out[0] = 0;
    return 0;
}
