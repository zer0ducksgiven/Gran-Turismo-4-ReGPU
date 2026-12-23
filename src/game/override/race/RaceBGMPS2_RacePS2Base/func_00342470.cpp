/* compiler: ee-gcc2.96-no-strict-aliasing */
/* Behind the sky and before the course: where the picture's alpha is not 0, which is where the sky set's scenery (the
 * mountains round a course) is and not its dome, depth 1 is written over the cleared 0. The picture is drawn onto itself
 * for that, depth only, with its alpha times the draw colour's tested against 0. */
#include "spr.h"
typedef int s32;

struct R { char pad0[8]; s32 w; char pad1[4]; s32 x; s32 y; s32 dx; s32 dy; };

extern "C" void func_00105728(void *);
extern "C" s32 func_00105818(void *);
extern "C" void func_004A1638(s32);
extern "C" void func_004A26F0(s32);
extern "C" void func_004A2750(s32, float);
extern "C" void func_004A2980(s32);
extern "C" void func_004A3230(s32);
extern "C" void func_004A4550(s32, s32);
extern "C" void func_004A6788(float, float, float, float, float, float, float, float);
extern "C" void func_004A6F10(s32, s32);
extern "C" void func_004AA168(unsigned);
extern "C" void func_004AB040(s32);

extern "C" void func_00342470(R *frame) {
    func_004A3230(2);
    float zero = 0.0f;
    func_00105728(frame);
    func_004A4550(3, 0);
    func_004A4550(2, 0);
    func_004A1638(5);
    func_004A1638(4);
    func_004A26F0(1);
    func_004A2750(7, zero);
    func_004A2980(0);
    func_004A6F10(1, 0xFF);
    float w = (float)frame->w;
    /* port: GT4 sets no draw colour here: it is the one the last picture's HUD ended with. As the time gap to the next car had
       faded to nothing its alpha was 0, no depth was written for a step, and Rygar Edition's night (src/host/envlight.h), which
       tells scenery from sky by it, painted the mountains as sky: a flash. Opaque white, and the old one back after. */
    unsigned *colour = (unsigned *)((char *)spr_base() + 0xC20);
    const unsigned clear = colour[0], draw = colour[1];
    func_004AA168(0x80FFFFFFu);
    func_004A6788(zero, zero, w, (float)func_00105818(frame), (float)frame->x, (float)frame->y, (float)(frame->x + frame->dx), (float)(frame->y + frame->dy));
    func_004AA168(clear);
    colour[1] = draw;
    func_004AB040(4);
    func_004A26F0(3);
    func_004A2980(0xFFFFFF);
}
