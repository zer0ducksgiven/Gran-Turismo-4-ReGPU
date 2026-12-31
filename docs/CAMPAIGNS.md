# Campaigns

A campaign is a GT Mode career of its own: its own halls and events, dealers and used cars, progression, rewards,
ending and saved games. The original career stays as it was, and you can keep as many campaigns as you like.

ReGPU uses [GT4 Revisited](https://github.com/matt-pulsipher/GT4-revisited)'s campaign format. The format, the editor's screens
and much of the code are theirs: GT4 Revisited is by Matthew Pulsipher and contributors, under the MIT licence
(`src/hal/campaign/LICENSE`). Their guide,
[GT Mode campaigns](https://github.com/matt-pulsipher/GT4-revisited/blob/master/docs/design/campaigns.md), describes every file and
key. This page says what is different here.

## Playing

1. Pick your Gran Turismo 4 disc (SCUS-97328) in the launcher.
2. Install the campaign's ZIP, and any packs it needs, in **Mods**.
3. Open **Campaigns**, choose the campaign, then **New game**. **Continue** goes back to a saved one.

Each campaign's saves are kept in `campaign_saves` beside the game, apart from your own memory cards. Removing a
campaign keeps them.

**Z-tune works in campaigns**, following your own switches: the Auction, trade-in, sales, random used lots, the Event
Synthesizer, the Championship Builder, Extended Grid, the lap multiplier and the rest. Where the campaign sets something
itself (a race's field or laps, an offer's price, which dealers exist), the campaign wins. Races and cars from
Z-tune's own places don't count towards the campaign's goals. The loose `events` folder and other mods' events stay out
unless the campaign includes them.

## Making one

Open **Campaigns**, then **Campaign creator**. Start from **Current disc** (the whole GT Mode, ready to change) or an
**Empty campaign**. **Check campaign** lists what would stop it from playing, and warns about anything the game can't do
yet. **Test campaign** plays it with a temporary save, and **Export ZIP** packs it for others.

## Not in the game yet

The creator and the file format accept these; the game does not do them yet, and **Check campaign** warns:

| Setting | What happens |
| --- | --- |
| An event's own `picture` or `icon`, and the generated art for new events | A disc event's banner and ticket picture stand in |
| `grid = listed` | The opponents line up as GT4 picks them |
| `catch_up = on` | The race keeps GT4's own |
| `tire_wear_scale` above `1x`, `fuel_usage_scale` | Wear and fuel as GT4 does them |
| An event's `points` | GT4's points |
| `repeat` on a reward earned by a license or a mission | Given once |
| Liveries | The factory paint; a campaign that requires one that isn't installed can't be played |
| Race rules (`[race1.rules]`: ballast, power, mandatory stops) | The race runs without them |
| `title` and `description` in other languages | The English (US) text |

Also, not yet warned about:

- Selling and trading in a car use GT4's own value for it, not the campaign's offer price. A car offered far below the
  disc's price can be bought and sold at a profit, so price with that in mind.
- A prize car drawn from a list keeps the usual paint choice for cars past the first, and the event page names only the
  first car of the list.
- Only dealers the disc has can be used.
- The new-game introduction still mentions transferring GT3 data when the campaign turns transfers off.
