/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned char u8;

struct Reader {
    const u8 *p;
    unsigned int get() { u8 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =
 return *p++; 
#undef return
}
};

/* Port: the voice mask at 0x28 is 64 bits (the EE loads it with ld). As an unsigned long it took
   4 bytes on this target, so the status read the bank pointer at 0x30 (channel 8 for every note)
   and the key and velocity came through the track's start cursor at 0x54: the sequenced music
   (menus, /music/us/ *.sqt) lost its place in the stream and never keyed a voice. */
struct Track {
    char pad0[0x28];
    unsigned long long time;
    int pad30;
    int status;
    char pad38[0x20];
    Reader in;
};

extern "C" void func_00611CF0(Track *t, int ch, int key, int vel);
extern "C" void func_0055AA28(Track *t, unsigned long long time, int ch, int key, int vel);

/* Note event: a velocity of 0 is a note off. */
extern "C" void func_0055B4B8(Track *t)
{
    int ch = t->status & 0xF;
    u8 key = t->in.get();
    u8 vel = t->in.get();
    if (vel != 0)
        return func_00611CF0(t, ch, key, vel);
    func_0055AA28(t, t->time, ch, key, 0);
}
