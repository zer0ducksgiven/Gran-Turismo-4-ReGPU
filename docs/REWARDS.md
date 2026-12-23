# What the Event Synthesizer and the Championship Builder pay

Both can be raced as often as you like, on any terms, so their pay must not beat the game's own events at the same point
in a career. `src/hal/vspec_pay.cpp` measures those events when it is first asked: the credits a kilometre for winning all
of one, with its bonus, the middle one of each hall. It reads the race table as this game has it, so a mod's or the
Spec II image's prizes count (held to between half and twice the disc's).

| Hall | Disc | With the Spec II image | Kilos a PS of the cars it stands for |
|---|---|---|---|
| Beginner | 227 | 391 | 9 and up |
| Professional | 651 | 651 | 4.5 |
| Extreme | 910 | 1,218 | 2.2 and under |

- **A win:** the rate for your car's weight to power (between two halls, between their rates) x the race's kilometres x
  difficulty (0.68 at 1, 1.0 at 5, 1.4 at 10) x 0.8 with fewer than four cars, + 1% a driver level. At least Cr. 300.
- **Places:** 100, 50, 35, 25, 15, 10%.
- **A championship:** 40% of its races' wins on top, for the title. **Single events:** 70% of a race's pay, no bonus.
- **The rate is the season's**, set by the car it was begun with (`season_rate`).
- **The prize car:** worth (its price) at most twice what the season pays, at least Cr. 12,000 (15 cars cost less): drawn from the dearer
  third of the cars that keep the rules within that, or of any cars when the rules let none that cheap in. A season
  begun before this keeps the car it was promised.
- **XP:** by place, difficulty and field as before; its length now counts by kilometres (the root of km / 5, 0.4 to 3.5
  times), not laps, so one lap of a short course is no quick way up.

Before 2026-12-23 a race paid 760 (difficulty 1) to 2,200 (10) a km whatever the car, a title half its races again, and
the prize car came from the dearest third of all that kept the rules, however short the season.
