/* compiler: ee-gcc2.96-no-strict-aliasing */
/* Loads a microprogram into VU0 or VU1 (at start-up, and the only one to do it this way) from a tag list on its stack.
 * GT4 port: there is nothing to load, the programs are translated (src/hal's VU1), and the DMA does not reach a native
 * thread's stack: it read whatever the game heap held at the address cut to 32 MB. With the PS2's memory that was
 * always zeros, an empty list; with more of it (the bigger grid, co-op) one start in six ran into the heap's data, and
 * the screen stood still for some seconds. */
extern "C" void func_004A12B8(int, int, int, int) {}
