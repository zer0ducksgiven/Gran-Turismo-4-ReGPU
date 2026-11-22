extern "C" float AutomaticFader__update(void *arg0, float t);

/* port: the MIPS leaves f12 (the frame time) untouched for the fader and returns its f0 */
extern "C" float RaceMusicDisplay__virtual_09(char *arg0, float t) {
    return AutomaticFader__update(arg0 + 0x28, t);
}
