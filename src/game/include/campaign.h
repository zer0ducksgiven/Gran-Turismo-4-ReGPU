/* A campaign being played (src/hal/campaign/runtime.cpp): what the game's own code asks of it. Without one every call gives
 * back what it was given, or nothing. */
#ifndef GT4_CAMPAIGN_H
#define GT4_CAMPAIGN_H
#ifdef __cplusplus
extern "C" {
#endif
/* the cars of the race `code`, of the n the game would give it (the campaign's own count; Extended Grid's where it says none) */
int gt4_campaign_field(const char *code, int n);
int gt4_campaign_laps_set(const char *label); /* 1: the campaign says how long it is (no lap multiplier) */
int gt4_campaign_place(const char *label);    /* the player's place on its grid, 1 pole; 0: not said */
int gt4_campaign_start(const char *label);    /* 1 rolling, 2 standing, 0: not said */
const char *gt4_campaign_alias(const char *key);  /* a series with another's texts, or 0 */
const char *gt4_campaign_menu(const char *command); /* the menus' scripts ask */
/* the dealers (src/hal/campaign/dealers.cpp, runtime/campaign_dealers.c) */
int gt4_campaign_price(const char *label, int price);             /* the counter's own, else price */
int gt4_campaign_not_for_sale(const char *label, int not_for_sale);
int gt4_campaign_used_offer(int row, int *out);                   /* seed added, paint, metres, price; 0: none */
int gt4_campaign_used_slot(int row);                              /* the sold mark's number; else row */
void gt4_campaign_used_note(void *car, int price);                /* a lot's car made with that price (-1 the game's) */
int gt4_campaign_used_price(void *car, int price);
/* runtime/campaign.c: the player put on his place, before a race without a session */
void gt4_campaign_grid(void *race);
#ifdef __cplusplus
}
#endif
#endif
