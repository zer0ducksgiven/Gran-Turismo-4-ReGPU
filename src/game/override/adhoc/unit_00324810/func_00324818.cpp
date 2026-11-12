struct S { char pad[0x10]; int unk10; };
extern int HSymID__GetName(int);

int func_00324818(S *arg0)
{
    return HSymID__GetName(arg0->unk10);
}
