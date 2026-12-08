/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct ResultLine {
    char pad0[0xB4];
    int changed;
    char padB8[0xC0 - 0xB8];
};
struct ResultArcade {
    char pad0[0x68];
    ResultLine lines[6];
    char pad[0x4F0 - 0x68 - 6 * 0xC0];
    int player_rank;
};
extern "C" void ResultArcade__setPlayerRank(ResultArcade *self, int rank) {
    if (gt4_grid_on() && rank > 5)
        rank = 5; /* GT4 port: grid > 6 cars: the results list has 6 rows; the player below 6th is shown in the last one */
    if (self->player_rank != rank) {
        self->lines[self->player_rank].changed = 1;
        self->player_rank = rank;
        self->lines[rank].changed = 1;
    }
}
