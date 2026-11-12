/* The one VU0 register file: hal::Vu0() (src/hal/vu0.cpp, layout hal::Vu1 in src/hal/vu1_rt.h).
 * The hand-written natives and the recompiled code (recomp_gen*.c) all read and write it, so a value
 * one leaves in vf20..vf31 / vi13 is what the next one sees, as on the EE where it is one set of registers.
 * struct gt4_vu0_regs must match the head of hal::Vu1 (static_assert in vu0.cpp) and
 * tools/gen_recomp.py's header. */
#ifndef GT4_VU0_H
#define GT4_VU0_H
struct gt4_vu0_regs { float vf[32][4]; float acc[4]; unsigned short vi[16]; float q, qnew, i; };
extern struct gt4_vu0_regs *gt4_vu0;
#define gt4_vu0_vf (gt4_vu0->vf)
#define gt4_vu0_m (&gt4_vu0->vf[28]) /* vf28..vf31, as float (*)[4] */
#define gt4_vu0_vi13 (gt4_vu0->vi[13])
/* VU0 data memory, 4 KB: PS2_VU0_DATA_BASE 0x11004000 (ps2tek Memory Map "11004000h 4 KB VU0 data memory") */
#define GT4_VU0_DATA ((float (*)[4])0x11004000)
#endif
