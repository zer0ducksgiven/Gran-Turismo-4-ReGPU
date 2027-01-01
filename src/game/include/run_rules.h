/* The twist of a challenge run's race (src/hal/run_core.h's Twist, by number), as the race itself asks for it */
#ifndef GT4_RUN_RULES_H
#define GT4_RUN_RULES_H
enum {
    RUN_RULE_NONE,
    RUN_RULE_WORN_TYRES = 3,
    RUN_RULE_FAST_WEAR,
    RUN_RULE_START_LAST,
    RUN_RULE_BALLAST,
    RUN_RULE_NO_AIDS,
    RUN_RULE_NO_HUD,
    RUN_RULE_MANUAL,
    RUN_RULE_HEAD_START,
    RUN_RULE_BONNET
};
#endif
