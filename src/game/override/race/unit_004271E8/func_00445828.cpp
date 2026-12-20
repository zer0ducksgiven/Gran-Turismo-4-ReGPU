/* The paints a car of the computer's, or a dealer's, may have. GT4 port: not the player's own (gt4: paints.h), which
   func_00445808 counts in */
struct Date { int w[8]; };
struct Rec { unsigned long long stamp, pad, variation; };

extern char D_006235A8[];
extern "C" int func_00443FB8(void *, long long);
extern "C" int func_00448820(long long stamp, Date *out);
extern "C" int func_004489A0(Date *d, int flag);

extern "C" int func_00445828(Rec *r)
{
    int n = func_00443FB8(D_006235A8, (long long)r->variation);
    Date d;
    func_00448820((long long)r->stamp, &d);
    if (func_004489A0(&d, 1))
        n--;
    return n;
}
