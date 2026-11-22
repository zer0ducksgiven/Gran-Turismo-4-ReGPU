void *func_0045A778(void *arg0, void *arg1, int arg2, float t);

/* port: called through the state object's table as (out, this, index, time); the MIPS sets its own
   offset and passes f12 (the time) through untouched */
void *func_0045AA40(void *arg0, void *arg1, int unused, float t) {
    func_0045A778(arg0, arg1, 0x25, t);
    return arg0;
}
