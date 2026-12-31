/* A campaign's grid place (include/campaign.h): the player's car moved to it before the race, where no session has made a grid. */
#include "../include/campaign.h"
#include "../include/rygar.h"

#define I(p, o) (*(int *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))

extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern void RaceOrganization__movePosition(void *race, int from, int to);

void gt4_campaign_grid(void *race)
{
    const int place = gt4_campaign_place(SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)));
    const int cars = I(P(race, 0x60), 0);
    int from;
    if (place <= 0 || cars < 2 || gt4_rygar_qualify_shown())
        return;
    from = I(P(P(P(race, 0x60), 8), 0), 0x3444); /* the player's place now, 0 first */
    if (from != (place < cars ? place : cars) - 1)
        RaceOrganization__movePosition(race, from, (place < cars ? place : cars) - 1);
}
