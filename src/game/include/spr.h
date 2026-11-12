/* Port replacement for gt4-decomp include/spr.h: the scratchpad work area is ordinary memory at
 * its PS2 address (src/hal/memory.h maps 0x70000000). */
#ifndef SPR_H
#define SPR_H

static inline void *spr_base(void) { return (void *)0x70002000; }

#endif
