/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port: tags the replay with its physics rate (func_0034DB30.cpp) */
struct Part { char pad[0xD4]; char mD4[4]; };
struct VEntry { short delta; short index; Part *(*fn)(void *, int); };
struct VObj { char pad[0x64]; VEntry *vtbl; };
struct Replay { char pad[0x1AA0]; int count; };
static inline Part *vcall72(VObj *o, int id) {
    VEntry *e = &o->vtbl[72];
    return e->fn((char *)o + e->delta, id);
}
extern "C" void AutomobileControlRecord__Manager__save(void *, Replay *, int);
extern "C" void gt4port_replay_rate_save(char *replay) throw();
extern "C" void RaceSplitBattleBase__saveReplayInputs(VObj *o, Replay *r) {
    gt4port_replay_rate_save((char *)r);
    r->count = 2;
    AutomobileControlRecord__Manager__save(vcall72(o, 0x100)->mD4, r, 1);
    AutomobileControlRecord__Manager__save(vcall72(o, 0x101)->mD4, r, 1);
}
