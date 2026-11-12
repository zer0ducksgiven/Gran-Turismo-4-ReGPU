#include "types.h"

/* a0 (the generator) passes straight through to func_00578598 */
extern "C" f32 func_00578598(void *rng);

extern "C" f32 mBlockTransition__getBlock(void *rng, f32 fparg0, f32 fparg1) {
    return ((fparg1 - fparg0) * func_00578598(rng)) + fparg0;
}
