/* GT4 port override: the draft dropped the float the EE passes through in $f12 and returned an
 * integer; 0x003F7CA8 takes (object, index, float) and returns a float (asm 0x00364CE0: a tail
 * call with only a0 changed). */
typedef int s32;
typedef float f32;

extern f32 func_003F7CA8(s32 a, s32 index, f32 value);

f32 func_00364CE0(s32 *arg0, s32 index, f32 value) {
    return func_003F7CA8(*arg0 + 0x600, index, value);
}
