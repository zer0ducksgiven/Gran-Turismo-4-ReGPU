/* Port: keep the cockpit in the fourth camera option. Stock GT4 maps unknown mounts to bumper. */
int RaceBase__getCameraMountModeToOption(int a) {
    switch (a) {
    case 0: return 0;
    case 1: return 2;
    case 6: return 1;
    case 21: return 3;
    }
    return 0;
}
