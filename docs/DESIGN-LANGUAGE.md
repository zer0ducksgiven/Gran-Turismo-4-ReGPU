# The launcher's design language

The launcher looks and behaves like a part of Gran Turismo 4. This page says how, so that a new page, or a new
control, fits in. The code: `launcher/GT4Launcher/wwwroot` (`app.css` has the look, `shell.js` the way one moves
about). Pictures of the game to compare with: any menu of GT4, first of all Home, Options and an event's dialog.

## Five rules

1. **It is GT4's, not like GT4's.** When the game has an answer (how a list looks, where the help goes, what a button
   sounds like), that is the answer. Where it has none, Gran Turismo 5 is the next place to look; the bar of pictures at
   the bottom comes from there.
2. **A controller first.** Everything can be reached and done from the sofa with the stick, one button to go on and one
   to go back. The keyboard and the mouse then come for free, never the other way round.
3. **Nothing from the game is shipped.** Its sounds, songs and pictures are made on the player's computer, from their own
   disc, the first time. The repository holds only what we drew, and pictures of races we took.
4. **It shows what is true.** The garage is the garage of the save, taken from the game itself. No car, no garage: an empty
   one. A number that isn't known is left out, not guessed.
5. **Easy first, all of it after.** The first page of a subject has the few things most players change. Everything else is
   behind **Advanced…**, in groups, none of it hidden or dropped.

## The page

One page, 1920 × 1080, that grows and shrinks with its window. **1 rem is 10 pixels of that page**
(`html { font-size: calc(min(100vw / 1920, 100vh / 1080) * 10) }`): write every size in rem, and nothing needs a second
layout. It has to be read at 960 × 540 and from the sofa: no text under 1.7 rem, and none that matters under 2 rem.

| Part | Height | What it holds |
| --- | --- | --- |
| Head | 9.8 | The page's name in Tinos, on the red of GT Mode fading to black. At its right: on Home the car, credits and date; elsewhere the experience |
| Page | the rest | On Home the garage; elsewhere grey checkers with dialogs on them |
| Bar | 19.6 | Nine tiles, the garage first and Exit last: Graphics, Sound and all else that is set once are groups of Options. Report a bug has a tile, so that it is found; Controls are in Options; Campaigns has a tile after Z-tune. The bar is only on Play and Update: a page with much to show has the whole screen instead, with a round back button before its name |
| Help | 9.4 | Black. What the pointed thing is in one line, the music at its left, the buttons that work here at its right |

A page of settings has three columns: its groups (34), the settings, and at the right the help on the one pointed at (54).
With one group only the first is left out. All the groups are to be seen at once: ten at most. Z-tune has a tile of its
own, with a page for each kind of feature, Spec II content, the randomizer and Rygar Edition. Mods has what the player installed.

Nobody should have to scroll. A page too long for one column has two or three (`data-way` in `index.html`: `cols2`, `cols3`), and then its
help is a strip below it (`under`) or on the rows themselves (`noside`). Only the list of a wheel's buttons is longer than the screen.

The picture in the help gives way to a long text by getting smaller. It never goes away, and nothing moves because
something was changed: the line that counts the changes is always there.

## Colour

The colours are variables at the top of `app.css`. Use them, not new ones.

| Name | Colour | For |
| --- | --- | --- |
| Head | `#6b3327` to `#120d0c` | The head only |
| `--cap` | `#2a221d` | A dialog's title, a tile's upper edge |
| `--row`, `--row-2` | `#98979c`, `#8a898e` | Rows, one lighter and one darker in turn |
| `--plate` | `#a3a2a8` | Text and buttons under the rows |
| `--ink`, `--ink-2` | `#111113`, `#3a3a3e` | Text on grey |
| `--focus` | `#ffd27a` to `#d9982a` | **Where the player is.** Nothing else is ever filled with it but the choice that is on and the button to go on with |
| `--amber` | `#f09a16` | A figure on black or on the garage's door |
| Green, red | `#0a4012`, `#6e1010` | Done and wrong, always beside a word that says it too |

One button in a dialog is amber: what most players will do next. Text on grey is dark, text on black is light. Grey text on
grey is only for what can't be used now, and it still has to be readable (a contrast of at least 3.5 to 1 for what can be used, 2.5 to 1 for what can't).
What is greyed can be pointed at like anything else, and says why when it is chosen: a box with its name, the reason and
what to do about it (`block` in `app.js`). `disabled` is only for a button that is busy for a moment.

## Letters

- **Archivo**, a little wide (118 %), 500 to 800: everything. It stands in for the game's own Eurostile-like letters.
- **Tinos** at 5.8 rem: the page's name in the head, and nothing else.
- Figures as GT4 writes them: `69,768`, `261HP`, `915kg`, `29 APR`.

Both are free (`wwwroot/fonts/README.md`) and shipped, so nothing is fetched.

## The parts

- **A tile**: a dark upper edge, a picture, one word. The pictures are one set, drawn after the ones in GT4's own menus
  (`tools/launcher_icons.py`): one real thing, satin, lit from above, its shadow to the lower right, all of it to be seen. The page shown has an amber
  frame, the one pointed at is amber.
- **A row**: its name at the left, and at the right what it holds, in a grey box 33 wide. A list has the black triangle, a
  switch the slide of GT4's Options, a number the little bars. A row pointed at is amber from edge to edge. An amber dot
  at its left: changed from what the experience set.
- **A group's heading** says what is on in words ("All 7 on", "5 of 7 on", "All off"), and one button says what it will do
  ("Turn all off"). Never two buttons "On" and "Off" side by side: nobody can tell which of them is the state.
- **A pill**: the game's round silver button. Amber when pointed at, or when it is the way on.
- **A dialog**: dark title, rows, buttons in the middle below. One at a time. It is left with the back button.
- **The arrow** points at what is chosen when the controller or the keyboard is used. The mouse has the same one, and never both.
  It moves as GT4's does: each sixtieth of a second it goes 15 % of the way that is left, while what it points at is lit
  at once, fades, and is lit again every 32 such pictures (`beat` in `shell.js`; both were measured in the game's menus).
- **What is tried out with the controller** (the sticks' deadzones) is shown live, large, on the screen where it is set.
- **The picture beside the graphics options** is what the settings draw, all of them together: the whole picture, and a part of
  it pixel by pixel (`preview.js`). A new graphics option gets its layer there, from the game itself
  (`tools/launcher_preview.py`), and what a still picture can't show stands in the line below it. The part close up is there
  only beside an option that is seen better in it (`CLOSE` in `shell.js`), and shows where: a gauge beside the gauges, as soon
  as one is pointed at. What the launcher can't know is an example, and is called one: a player's own texture pack.
- **A mod's options** are there while the mod is on. Off, its page is its switch and what it is.
- **Pictures of controllers and wheels** are our own drawings (`wwwroot/drive`), lit from above, on GT4's grey, with no
  maker's name. What is held or pressed on the real one shows on the picture.

## Moving about

| | PlayStation | Xbox | Keyboard |
| --- | --- | --- | --- |
| Move | stick, D-pad | stick, D-pad | arrows |
| Select | Cross | A | Enter |
| Back | Circle | B | Esc |
| The group before, after | L1, R1 | LB, RB | Q, E |
| The other thing a row does (its "…" button; the Campaign creator) | Square | X | X |
| Look about in a page | right stick | right stick | Page Up, Page Down |
| Music | L3 | LS | M |

- The help bar shows the buttons of what was used last, and only those that do something here.
- **The arrows only ever move.** Nothing changes because someone went past it. Select opens a list, turns a switch, or
  takes hold of a slider: then the arrows change it, Select keeps it and back puts it as it was. While it is held
  its two ends become amber arrows, inside the slider (grey where it can go no further, bright for a moment when pressed),
  what isn't being changed steps back a little, and the help bar says the buttons. Nothing is laid over the page.
- **Looking about is not moving.** The right stick, Page Up and Page Down and the mouse's wheel scroll a page, and the pointer
  stays on what it was. As soon as it is moved, the view is back at it. Up and down also show the words above the first row
  and under the last one before the pointer goes elsewhere, and never lead to the groups: those are beside the page.
- **The pointer is the player's.** It moves when they move it, and stays where it is when a page changes under it: on a tile
  or a group it stays there, and pressing it again (or right) leads into the page. Only when the thing it points at goes away
  does it move, to the nearest one.
- Left leads to what is beside, and from the first thing in a row to the groups. Right leads back to the row one came from.
- A direction that is held moves again after a third of a second, and then ten times a second, as in GT4.
- A press shows in the next picture. On Linux that takes care: read "slowBeat" in `shell.js` before anything there moves by itself.
- From everywhere, back leads Home.
- A page comes back to where it was left.
- A choice is saved as it is made. There is no Save button and no "are you sure", except for Exit, for what can't be
  undone, and for what changes many things at once (another experience).
- Steam Deck and Big Picture: the whole screen. Elsewhere: a window (Options, This launcher).

## Sound

GT4's own: `cursor` when another thing is pointed at (the mouse too), `ok` for whatever is selected (what was chosen
already, Close, Cancel and the Play tile as well), `cancel` for the back button and nothing else, `disable` for what can't
be done now. One sound for one act. The five songs of the World Map play, and the corner of the help bar has their name and
loudness on every screen, the first start's too; a press there leads to the song, the loudness and Mute. They stop when the
game starts or the window is hidden. Without a disc, silence, and no message about it.

## Words

Short and plain, for someone who has never opened a settings page.

- Say what the player gets, then what it costs: "Sharper far away. Needs a stronger graphics card."
- A button says what happens: "Choose a file…", "Back to Controls". Not "OK" when there is a better word.
- Every option, and every button beside one, has its explanation in the panel on the right: one to four short sentences.
- No key names of `gt4.ini`, no names of techniques without what they do.
- A thing has one name everywhere, the game's own if it has one: garage, memory card, driving aids.
- When something went wrong: what, and what to do now.

## An experience

Original, Original HD, Enhanced and Z-Tune (recommended). The first start leaves Original out: it is in Options. Mods, Rygar Edition among them, are no part of an experience. Each has a picture that fills the screen (a
track and a car of its own, the car whole and above the words, soft or sharp as the experience is, never blocky), two
sentences and three facts. Z-tune has its logo for a title (`tools/ztune_logo_svg.py`). An experience sets only what makes it what it is (`GameSettings.ExperiencePatch`). The
player's screen, language, controls, driving aids, race rules, saves and sound are theirs, and stay as they are.

## The first start

The disc, then the experience, then how one drives, and then the garage: one question a screen, each with its answer already
pointed at, each to be changed later. While the disc is read the garage's door is shut, and what is being done is written
on it. Going back is always possible, and nothing chosen is lost.

These are questions for a new player. Someone who has a save, or settings from any earlier version, goes to the garage; if
their disc isn't where it was, that alone is asked. Choosing what they have already never resets anything.

## Campaigns

The first page lists what can be played (GT4's own GT Mode first, so that one can get back to it) and, at the right, the
chosen one's New game, saved games and Delete. The button to the Campaign creator stays under the list.

The creator is GT4 Revisited's: its pages, words and limits come from the game's helper, and the launcher only draws them
(campaign.js). Rows at the left, with headings, values and chevrons; a dark panel at the right that tells of the row pointed
at; the message and the pinned button under the rows. These lists are long (every car of a maker, every event of a hall), so
here the rows do scroll: the message and the button stay, and a page comes back to where it was. Back walks one page at a
time. A slider's row counts as a whole when going up and down.

## Before a new page is done

- Used from start to end with a controller only, with the keyboard only and with the mouse only.
- Looked at in 1920 × 1080, 1280 × 720 and 960 × 540, with a long car's name and with no save.
- On Linux too (WebKitGTK draws on the processor there: no blurs over the whole page, no `filter` on what moves: it leaves pieces behind).
- Smooth there: no picture of the page may take longer than 30 ms at 1920 × 1080. What costs time is drawing, not scripts, so
  drawings, chequers and soft shadows are drawn once into a canvas or a picture and then copied (`paint.js`): no SVG on the page,
  no `box-shadow` that is blurred or large, no `conic-gradient`. Long work is cut into slices of a few milliseconds.
- In `tests/launcher/page.mjs`, which opens every place in every size and fails when something doesn't fit.
