/* Port replacement for gt4-decomp include/ee_kernel.h. Interrupt handlers run as host callbacks,
 * so their exit sequence is nothing; there is no $gp to switch between modules. */
#ifndef EE_KERNEL_H
#define EE_KERNEL_H

#define ExitHandler() ((void)0)

static __inline__ void *GetGp(void) { return 0; }
static __inline__ void *SetGp(void *gp) { (void)gp; return 0; }

#endif
