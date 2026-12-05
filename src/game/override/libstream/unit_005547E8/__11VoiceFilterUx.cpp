/* compiler: ee-gcc2.96-no-strict-aliasing */
/* VoiceFilter::VoiceFilter(u64 mask) at 0x0055CFE8. Upstream defines only the C++ constructor; C
   callers here name it func_0055CFE8 or __11VoiceFilterUx, so those C names are defined too. */
#include "libstream/voice_filter.h"

extern VoiceSystem SDDRV__VoiceSystem__master_;

static void init(VoiceFilter *f, unsigned long long mask)
{
    f->system = &SDDRV__VoiceSystem__master_;
    f->enabledConstraints = 0;
    f->voiceId = 0;
    f->excludedFlags = 0;
    f->requiredFlags = 0;
    f->ownerCriterion = 0;
    f->criterion20 = -1;
    f->criterion24 = -1;
    f->channelCriterion = -1;
    f->keyCriterion = -1;
    f->selectionMask = mask;
}

VoiceFilter::VoiceFilter(unsigned long long mask)
{
    init(this, mask);
}

extern "C" void func_0055CFE8(VoiceFilter *self, unsigned long long mask)
{
    init(self, mask);
}

extern "C" void __11VoiceFilterUx(VoiceFilter *self, unsigned long long mask)
{
    init(self, mask);
}
