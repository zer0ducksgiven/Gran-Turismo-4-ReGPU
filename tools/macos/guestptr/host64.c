/* Plain 64-bit build of the same game code, for reference output */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
void* gmalloc(uint32_t n) { return calloc(1, n); }
int game_main(void);
int main(void) { printf("hash %08x\n", (unsigned)game_main()); return 0; }
