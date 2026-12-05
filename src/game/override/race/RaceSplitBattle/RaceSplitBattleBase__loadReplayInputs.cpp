/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port: notes the replay's physics rate (func_0034DB30.cpp) */
struct Part { char pad[0xD4]; char mD4[4]; };
struct VEntry { short delta; short index; Part *(*fn)(void *, int); };
struct VObj { char pad[0x64]; VEntry *vtbl; };
static inline Part *vcall72(VObj *o, int id) {
    VEntry *e = &o->vtbl[72];
    return e->fn((char *)o + e->delta, id);
}
extern "C" char *AutomobileControlRecord__Manager__load(void *, char *, int);
extern "C" void gt4port_replay_rate_load(const char *replay) throw();
extern "C" void RaceSplitBattleBase__loadReplayInputs(VObj *o, char *r) {
    char *p = r + 0x1AA4;
    gt4port_replay_rate_load(r);
    p = AutomobileControlRecord__Manager__load(vcall72(o, 0x100)->mD4, p, 1);
    AutomobileControlRecord__Manager__load(vcall72(o, 0x101)->mD4, p, 1);
}
