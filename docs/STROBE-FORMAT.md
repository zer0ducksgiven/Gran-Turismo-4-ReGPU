# GT4 "Strobe" movie format (.strb) - notes for editing the race pause menu

(Notes from reading the decompiled Strobe player against the disc's pause movie; the tools it names, strb.py and pause_dump.txt, are scratch files outside the repository. Used by src/hal/pause_menu.cpp.)

Files: `menu/common/pause.strb` (61,616 bytes, the one `RacePause` loads; the name constant `D_006A2A60` is
the bare string `"pause.strb"`, see `data/strings/006A/D_006A2A60.c`), plus two older/smaller variants
(`menu/pause.strb`, `menu/US/pause.strb`) that parse with the same code.
Tool: `strb.py` (`dump`, `check`, `roundtrip`, `selftest`). Dump of the real file: `pause_dump.txt`.

Legend: **[C]** confirmed by reading the decomp function named; **[D]** confirmed from the data in the three
files; **[I]** inferred (SWF/AVM1 analogy or behaviour), not traced to a reader; **[?]** unknown.
All offsets are file offsets, little endian.

## 0. The one fact that matters for editing

**The file is a memory image. Every pointer in it is an absolute FILE OFFSET (0 = null).**
`func_00473CC0` (called from `func_003C31C8` right after `StrobeHandler__readFile`) adds
`delta = loadAddress - oldBase` to every pointer field (oldBase is the u32 at +0x0C, 0 in the file) by walking
the tree with per-record relocators (list in section 3). There are no relative offsets, no size fields per
record, no index tables other than (offset,count) pairs. Consequences:

* Anything may live anywhere. Arrays can be moved to the end of the file and repointed; nothing else points at
  an array (records are referenced by INDEX, e.g. a track says "sprite 11", not "offset 0x25c").
* Growing an array in place is impossible only because the next thing follows it; the answer is
  "copy the array to the end of the file with the new records, repoint the one (offset,count)" -
  `Strb.grow_block()` does this for the 18 top level arrays. Appending never moves any other byte.
* Inserting bytes in the middle is also exact (`Strb.insert_bytes`: add N to every pointer that is >= the
  insertion point, fix the size fields). Proven by `strb.py selftest` (inserts at 7 record boundaries, parses
  the result and compares all content) on all three files. It is the fallback; append-and-repoint is simpler.
* `parse -> write` is the identity (the image is the file; `strb.py roundtrip`, byte identical on all three
  files). A "full re-serialise" is NOT needed.
* Pointer fields are enumerated by the relocators, so `Strb.ptrs` (876 fields in pause.strb) is the complete
  list; coverage check (`strb.py check`) shows every non-pointer byte left unclaimed is alignment padding.

Float fields and records must stay 4-byte aligned (the EE loads floats aligned). Strings can sit anywhere.

## 1. Header (0x00 .. 0x2F) and block table (0x30 .. 0xBF)

| off | field | notes |
|---|---|---|
| 0x00 | `'STRB'` | |
| 0x04 | u32 0 | |
| 0x08 | u32 file size | equals file length in all three files |
| 0x0C | u32 base | 0 in file; loader sets it to the load address [C func_00473CC0: `delta = self - base`] |
| 0x10 / 0x14 | f32 640 / 480 | stage size (func_00473900 maps rects into 640x480) [I] |
| 0x18 | u32 0x00999999 | background colour [I] |
| 0x1C | f32 30.0 | frame rate: `t = seconds * [0x1C]` [C func_004742A0] |
| 0x20 | u16 99, u16 1 | **total frames of the movie**: `if (!((f32)[0x20] <= t))` keeps drawing only while t < frames [C func_004742A0]. Equals the root sprite's frame count. **Must be raised if you add frames after 99.** |
| 0x24-0x2F | zero | [?] |
| 0x30 + 8*i | (base u32, count u32) x 18 | block table. i = 0..17 |

Block i = (offset of an array, record count). The loader relocates block bases in this order: 0,1,2,3,17,4,5,6,..16.
Block 17's base equals the file size and its count is 0 in all files (`strb.py` keeps it equal to the size when
it appends; the engine only adds delta to it).

| block | rec size | what | reader |
|---|---|---|---|
| 0 | 36 | **sprite** (movie clip; sprite 0 is the root timeline) | func_00474568 (`t30`), reloc func_00474430 |
| 1 | 24 | **shape** (track type 0) | func_0047EA08 (`t38`), reloc func_0047E988 |
| 2 | 40 | track type 1 object (weighted, own `+0x20` list) - none in pause.strb | func_0047F258 (`t40`), reloc func_0047F1D8 |
| 3 | - | pointer only, unused here | |
| 4 | 24 | **font** | func_00479CA0 (`items + idx*0x18`), reloc func_00479730 |
| 5 | 48 | track type 4 object - none in pause.strb | func_00479958 (`t58`), reloc func_004798D0 |
| 6 | 52 | **text field** (track type 5) | func_00479CA0/func_00479C70 (`t60`), reloc func_00479BB8 |
| 7 | 8 | 33 x (u32,u32), unknown | not relocated [?] |
| 8,10,11 | - | pointer only, empty | |
| 9 | 12 | 3 x {ptr -> 8 bytes, u32 2, u32} (8 bytes look like two RGBA texels) | reloc func_00479098 [?] |
| 12 | 20 | empty, ptr at +4 | reloc func_004790B0 |
| 13 | 64 | 27 x 4x4 float matrix (0.25 scale etc.) | plain data [?] who uses |
| 14 | 20 | **button** (track type 6) | func_00479180 (`tA0`), reloc func_00479160 |
| 15 | 8 | **action block** {code ptr, byte size} | func_00481218 |
| 16 | 16 | blob {ptr, size, u16 w, u16 h, 0}: image/palette data (14, 24 KB) | func_004790D0 [?] |
| 17 | 24 | track type 7 object, ptr at +0x10, empty here | func_0047D710 (`aB8`), reloc func_0047FA40 |

## 2. Records

### 2.1 Sprite (block 0, 36 bytes) [C relocator func_00474430 + func_00474A40/func_00480100]

| off | field |
|---|---|
| +0x00 / +0x04 | tracks: ptr to array of 40-byte tracks, count |
| +0x08 / +0x0C | frame actions: ptr to array of u32, count. `u32 = (action index << 16) \| frame` [D]. Sorted by frame in the file. Action index is an index into block 15 |
| +0x10 / +0x14 | labels: ptr to array of 12-byte `{u32 frame, ptr name, u32 len incl NUL}`, count. **Sorted** (ASCII, upper case): looked up with `std::lower_bound`-style search (func_00474A40), comparator uppercases the stored name (func_00605850) so a script's `'screen_setting'` finds `SCREEN_SETTING` |
| +0x18 / +0x1C | "seqs" (ptr to 8-byte `{ptr,len}`), count - **empty in every sprite of all three files** [D] |
| +0x20 | u32 frame count of this clip (root = 99) [D] |

`gotoAndPlay("label")` -> `func_00480648` -> `func_00474A40` returns the frame, `func_00480638` stores it.
Frame numbers in labels and in frame actions use the same 0-based numbering [D: NavigateAll action at frame 3 = label MENU_NORMAL].

### 2.2 Track (40 bytes, the elements of a sprite's tracks array) [C: func_00474B50, func_0047D710, func_0047D280, func_00480100, func_004803B8, func_004801C0]

| off | field |
|---|---|
| +0 s16 | **type**: 0 shape(b1), 1 b2, 2 sprite(b0), 4 b5, 5 text(b6), 6 button(b14), 7 b17 |
| +2 s16 | **start frame** (instance is created when `frame >= start`) |
| +4 s16 | **end frame** (exclusive: alive while `start <= frame < end`, func_004803B8 `t >= lo && t < hi`) |
| +6 s16 | **index** into the table selected by type |
| +8 u16 | **depth / instance key** (func_004801C0 matches existing instances by this id: same depth = same display slot). Draw order = depth order |
| +0xA u16 | nesting count (`sub`, func_00480518 `flag`); 0 everywhere in pause.strb |
| +0xC u32 | clip-event flags [I: SWF values; 0x40 = keyDown seen on the BRIGHTNESS slider] |
| +0x10 / +0x14 | events: ptr to 8-byte `{u32 eventflags, u32 action index}`, count [D] |
| +0x18 / +0x1C | **keys**: ptr to 36-byte keys, count. Key used at frame f is `keys[min(f - start, count-1)]` (func_0047D280) - one key per frame, last key held; func_00474B50 lerps between consecutive keys |
| +0x20 / +0x24 | **instance name** ptr + length incl. NUL. Only valid when length != 0 (the pointer may be non-null garbage otherwise) |

**Tracks of a sprite MUST be sorted by `start`** (func_00480100 walks the array with an index and `break`s at the first track
whose start is in the future). A track added at the end with an early start is never created.

Key (36 bytes) [C func_0047E400 / func_00474E88 / func_00474E08]: `f32 angle, f32 skew, f32 scaleX, f32 scaleY, f32 x, f32 y`
(matrix: row0 = scaleX*(cos,sin), row1 = (-scaleY*sin + skew*row0.x, scaleY*cos + skew*row0.y), translation (x,y));
`u8 r,g,b,a` at +0x18 (0x80 = 1.0; fade-ins ramp a = 00,2a,55,80); u32 at +0x1C (colour add/flags, 0); f32 at +0x20 (weight, lerped).

### 2.3 Shape (block 1, 24 bytes) [C reloc; D data]
`f32 x0,y0,x1,y1` bounds, then +0x10 ptr/+0x14 count -> 8-byte groups `{ptr,count}` -> 12-byte subs `{u32 w0, ptr, count}`
-> 20-byte items `{u32 style(0x1ffff), f32/u32 a, b, ptr -> count x 20-byte points, u32 count}` (item ptr at +0xC, count at +0x10 [D: gap sizes = count*20]).
A point is `{f32 0, c.x, c.y, p.x, p.y}`: an outline of line/quadratic segments; item a,b = start point. The panel body is a rounded rectangle
(shape 3: 192x104, shape 14: 192x134, shape 15: 192x74). Points are plain data - to make a taller panel clone the shape and change y values.

### 2.4 Text field (block 6, 52 bytes) [C func_00479CA0, func_00479C70, reloc func_00479BB8]
`+0 f32 x0, y0, x1, y1` rect; `+0x10` colour (4 bytes); `+0x14 s16` font index (block 4); `+0x16 u16` size (scale = size/1024); `+0x1B u8` alignment 0-3 (func_004738A0);
`+0x22 s16` leading; **`+0x2C` ptr to the string that is drawn, `+0x30` its length incl. NUL** (drawn only if +0x30 != 0); `+0x24` ptr (also
relocated, points to the same string in the file) [?: probably initial text / variable name]. Rendered string goes through the text callback
`func_00481168` (translation hook, installed with func_00475D88; `RacePause` does not install one, so the literal is drawn).

**Labels are plain NUL terminated strings; changing a label = append the new string, point +0x24 and +0x2C at it, set +0x30.** (Same length or shorter can be overwritten in place.)
Text 0 "Paused", 1 "Screen Setting", 2 "CONTINUE", 3 "EXIT", 4 "Paused", 5 "RETRY", 6 "Paused", 7 "Screen Setting", 8 "OK", 9 "-" (slider value, name TEXT),
10 "Contrast", 11 "Brightness", 12 "Exit Sure?", 13 "Paused". Each state of the menu has its own title copy.
Dynamic text: a script writes the `text` property of the instance named `TEXT` (action 37 `text.text = v`) [C interpreter 0x4F SetMember].

### 2.5 Font (block 4, 24 bytes)
`+0 groups ptr, +4 count (0 here)`, `+8 ptr, +0xC len` -> spec string `"hm_16*80,80"` / `"hm_16*97,100"` / `"hm_16*85,85"` (font `hm_16`, x/y scale %), `+0x10,+0x14` = 0x04000000 [?].
Count 0 selects the system font path in func_00479CA0 (`e->unk4 == 0`).

### 2.6 Button (block 14, 20 bytes) [C reloc func_00479160, func_00479180; I fields]
`s16 up, over, down, hit` = **sprite indices** for the four states (func_00479180 draws `items[first s16]`); `u16 0; u16 eventMask`
(= OR of the handler event masks: 5 for ok+cursor buttons, 0xA1 for the slider button [D]); `+0xC` ptr -> handlers, `+0x10` count.
Handler = 4 bytes `{u16 event, u16 action index}`. Event 4 = press/Cross (fires `func_00476500`/owner slot 0x10), event 1 = rollOver = focus gained
(`func_00475870` -> `func_004756F8`) [I]. Button 0 (Screen Setting): `4 -> action 42 ('ok' sound + _parent.inactivateButton() + play)`, `1 -> action 43 ('cursor' sound)`;
button 1 (CONTINUE) `4 -> 44 ('cancel')`, `1 -> 45`; buttons 2,3,4: `4 -> 46/48/50 'ok'`, `1 -> 47/49/51`; button 4's rollOver (action 51) also does `_root.sel = 0`;
button 5 (slider hit area) `0xA1 -> action 52`: `_root.sel = this._name; play_sound('cursor')`.

### 2.7 Action block (block 15) = AVM1 bytecode [C strobe__ActionInstance__doAction]
`{ptr, size}`. Standard Flash AVM1 subset: ops < 0x80 have no payload; >= 0x80 are followed by a u16 length. Implemented: GotoFrame 0x81, ConstantPool 0x88, Push 0x96
(types 0 str, 1 f32, 2 null, 3 undef, 4 reg, 5 bool, 6 double (halves swapped), 7 int32, 8 const8, 9 const16), StoreRegister 0x87, DefineFunction 0x9B (name, nargs u16, arg names, body size u16),
If 0x9D, Jump 0x99 (s16 relative), With 0x94, plus the arithmetic/compare/variable/member/call ops listed in `strb.py` (`OPS0`). Not implemented (printed and ignored): GotoLabel 0x8C, GotoFrame2 0x9F, GetURL, WaitForFrame, SetTarget. `Stop` 0x07 / `Play` 0x06 act on the executing clip.
Identifiers are upper-cased before lookup (func_00480FE8), so script names are case-insensitive; string VALUES are not.
`CallFunction`: stack = `[arg_n .. arg_1, nargs, name]` (name on top). **Lookup order**: With scopes, local function, the clip's methods, built-in table (func_00476698), and finally the **C callback** (func_00481190) with `(name, nargs, stack)` - this is how the movie reaches `RacePause__callFunction`.
`CallMethod` on a script-defined function (type 13) runs it, otherwise the native clip methods (`gotoAndPlay`, `play`, `inactivateButton`, ...) in func_004856F8.
Properties via GetProperty index into table D_00624838 (index 13 = `_name`).

Frame-action wiring [D]: root actions 1.. at the frames in sprite 0's `+8` list. Action 1 (frame 0): `topMenu` = menu_no_screen_no_retry / menu_retry / menu_no_screen / menu_normal chosen with
`RETRYENABLE()` and `SCREENSETTINGENABLE()`, `confirm = CONFIRMEXIT()`, then `this.gotoAndPlay(topMenu)`.
Action 0 = the key handler (`keyDown` event of the BRIGHTNESS track): `s = _root.getSel(); if (s != 0) { key 37 -> s.dec(), key 39 -> s.inc() }`.
Action 12 (root frame 68, SCREEN_SETTING): `function getsel() { if (sel == 0) return 0; return eval(sel) }  NavigateVertical(); sel = 0;`.
Action 37 (frame 0 of the slider sprite 25) defines `settext`, `inc`, `dec`; `min=-5; max=5; v = DEFAULTVAL(this._name) + 0; settext()`.
`settext`: `text.text = (v > 0 ? "+" + v : v); SETVAL(v, this._name)`.
`inc`/`dec`: `v++` (clamped to max/min, plays `disable` sound on a clamp), `ra.play()`/`la.play()` (arrow clips LA/RA flash), `settext()`, `PLAY_SOUND('cursor')`.

## 3. Relocation tree (complete list of pointer fields; `Strb.ptrs`)
`func_00473CC0` + callees [C]:
block bases 0..17; sprite: +0 (tracks) -> track +0x10, +0x18, +0x20; sprite +8; sprite +0x10 -> label +4; sprite +0x18 -> seq +0;
shape +0x10 -> group +0 -> sub +4 -> item +0xC; type1 +0x20 -> group +0 -> sub +4 -> item +0x14; font +0 (groups of 12B, each reloc as 8B+...) and +8;
type4 +0x28 -> item +0x10; text +0x24, +0x2C; block 9 +0; block 12 +4; button +0xC; action +0; blob +0; block 17 +0x10.
Unlisted fields (counts, sizes, indices, event masks, frame numbers) are never touched by the loader.

## 4. The race pause movie, as built [D unless marked]

Sprite 0 = root, 99 frames, labels (frame): CONFIRM 83, MENU_NORMAL 3, MENU_NO_SCREEN 35, MENU_NO_SCREEN_NO_RETRY 51, MENU_RETRY 19, SCREEN_SETTING 68.
Each state is 16 frames: label frame (`NavigateAll`), `stop` 4 frames later, `stop` at the last frame.
Chosen at frame 0 by action 1 from `RETRYENABLE`, `SCREENSETTINGENABLE`; `CONFIRMEXIT` selects the confirm page after EXIT.

**How the three buttons are defined and placed.** Each menu button is a small sprite `S` = { track button[k] (frames 0..1), track sprite[A] (frames 1..15, the press animation) },
frame actions `0 -> stop`, `14 -> <click action>`. `button[k]` points (up/over/down/hit) at four state sprites whose text track shows the label.
 * Screen Setting: sprite 7, button 0, state sprites 28/29/30/31, animation sprite 6 (= sprites 3,4,5), text[1]; click (frame 14) = action 23 `_root.gotoAndPlay('screen_setting')`.
 * CONTINUE: sprite 11 (instance name `DEFAULT`), button 1 (states = sprites 32-35), text[2]; click = action 26 `EXIT_MENU('continue')`.
 * EXIT: sprite 15, button 2 (states 36-39), text[3]; click = action 29: `if (_root.confirm) _root.gotoAndPlay('confirm'); else EXIT_MENU('exit')`.
 * RETRY: sprite 19, button 3 (states 40-43), text[5]; click = action 32 `EXIT_MENU('retry')`. OK/BACK: sprite 23, button 4 (states 44-47), text[8]; click = action 35 `_root.gotoAndPlay(_root.topMenu)`.
 * The CONFIRM page (frames 83..99) reuses the CONTINUE and EXIT buttons (sprites 26, 27 wrapping sprites 10 and 14; click actions 39 / 41) under the title `Exit Sure?`.
They are placed by root tracks (type 2) per state; spacing 30 px, x = 319.2..320.2:
 * MENU_NORMAL (frames 3..19): CONTINUE y 198.2 (depth 10, instance `DEFAULT`), EXIT y 228.2 (depth 12), Screen Setting y 258.2 (depth 8).
 * MENU_RETRY (19..35): CONTINUE 198.2, RETRY 228.2, EXIT 258.2, Screen Setting 288.2 (depths 8,10,12,14). MENU_NO_SCREEN (35..51): RETRY, CONTINUE, EXIT. MENU_NO_SCREEN_NO_RETRY (51..67): CONTINUE, EXIT.
 * Panel: root tracks 0-5 (shapes 0-5, whole movie) + per-state body shape: MENU_NORMAL shape 3 (192x104 at (224,178)), MENU_RETRY shape 14 (192x134), NO_SCREEN shape 3, NO_RETRY shape 15 (192x74), SCREEN_SETTING shape 14, CONFIRM shape 3.
   Bottom corners are shapes 4/5 in tracks 4/5 with one key per frame: y = 278 (104-high), 308 (134-high), 248 (74-high). Title text per state (text 0/4/6/7/13), position (218.95,163.45).

**How the cursor / navigation finds buttons** [C for the list, search and flags; I that the registering objects are the placed button instances]: the player keeps a singly linked list of "nodes" at player+0x24 (link at node+0x8C, position at node+0x90,+0x94 = the button's centre in 640x480 space), registered each frame by every visible (not hidden, +0x98 == 0) button instance (func_004852F8/func_00475C88). The current node is player+0x28. Pad Up/Down/Left/Right arrive as key codes 0x26/0x28/0x25/0x27 (func_003EBF40 -> func_003EBEB0 -> func_00476380); `func_00475BB0` moves the focus with `func_00475AF0`, a **geometric nearest-node search in that direction** (func_004759B0/004758B8). Flags player+0x14 (horizontal) and +0x18 (vertical) enable the axes; `NAVIGATEVERTICAL` sets (0,1), `NAVIGATEALL` (1,1) (RacePause__callFunction). Cross = key 0x20 -> button press; Circle = 0x1B. So **a new button needs no registration**: placing a button instance on the stage makes it a node, and it is reached by the geometric search (keep it ~30 px below, same x). The PC mouse code (func_003EBF40) relies on the same node list.

**Screen Settings page** (frames 68..83; root tracks 25-31): panel shape 14 (134 high), title text[7], OK button sprite 23 at (319.2,292), two slider sprites (**sprite 25**, name `CONTRAST` at (320.05,256.85) and `BRIGHTNESS` at (320.05,211.85), 45 px apart) each with its label text track (text 10 "Contrast" at (246.65,231.15), text 11 "Brightness" at (246.5,186)). Sprite 25 = 5 tracks: shape 16 (the slider box), arrow sprites `LA` and `RA` (sprite 24), `button[5]` (hit area: states sprites 48,49,49,50, a rollOver sets `_root.sel`), and text 9 named `TEXT` (the value readout). Its frame-0 action is action 37 (above). The BRIGHTNESS track carries the only key handler (`keyDown -> action 0`); it dispatches to whichever slider `sel` names.
**SETVAL / DEFAULTVAL** [C RacePause__callFunction, func_003C3238]: `SETVAL(value, name)` (name on top of the stack) writes `which = (strcmp(name,"BRIGHTNESS") != 0)` -> 0 brightness, **any other name -> 1 contrast**, into `Values{brightness,contrast,c,d}` at `D_00622F4C+0x39e34` (normal) or `+0x39e44` (mode != 0). `DEFAULTVAL(name)` returns the same field as a number. `PLAY_SOUND(name)`, `EXIT_MENU('exit'|'retry'|'continue')` (state 4/5/3), `RETRYENABLE()`, `SCREENSETTINGENABLE()`, `CONFIRMEXIT()` return 1/0 from RacePause fields; any other function name is silently ignored (returns undefined). **So a slider with a new name is useless until the C side (`func_003C3238` + the `switch(which)` in RacePause__callFunction, in the game override tree) maps the name to a setting.** The range/step (-5..+5, step 1) and the "+" formatting are in the slider's action 37, not in C.

## 5. What is still unknown
* Block 7 (33 x 8 bytes), block 9 (3 x 12), block 13 matrices, block 16 blobs (reader not found; textures/palettes for the 3 fonts? shapes do not index them).
* Track +0xC meaning beyond "clip event flags" (only value seen: 0x40 on one track; handler dispatch not traced), +0xA (nesting) always 0.
* The "seqs" (+0x18) list of a sprite is empty in every sprite of all three files, while `func_00474568` indexes it - the runtime path that makes the timeline visible (func_00480100 / func_004803B8 / func_004801C0, confirmed above) does not use it. If a clone misbehaves, check this first.
* Text +0x24/+0x28, font +0x10/+0x14, shape item a/b, sub w0 (0x1, 0x2.. or 0x300001c = blob/colour style?).
* Whether the engine bounds-checks the header frame count (+0x20) when playing a sprite other than the root.
* **Nothing here was run in the game.** The structural claims were verified by parsing three real files and by the insert/append self test; behaviour claims come from the decomp.

## 6. Recipe: edit the real file (all steps append at the end; use `Strb.grow_block` / `append` / `add_string`)

General rules: keep tracks sorted by `start`; labels sorted upper case; new arrays 4-aligned; keep `button +0xA` = OR of handler masks; update header u32 at 0x08 (append does) and u16 at 0x20 when frames are added; unused depths in `lim`.
Records of a clone may **share** their key arrays / handler arrays / frame-action arrays with the original (read-only data, referenced by pointer) - only the records you change need new arrays.

### (a) Fourth button "Camera Settings" below Screen Settings (MENU_NORMAL; do MENU_RETRY the same way with +30)
1. Text: `add_string("Camera Settings")` -> off,len. Clone text record 1 (52 bytes), set +0x24 and +0x2C = off, +0x30 = len. `grow_block(6, [rec])` -> new text index **14**. (Optionally a second record cloned from text 7 for the page title.)
2. Sprites to clone (block 0, 36 bytes each; give each a new tracks array = copy of the 40-byte tracks with the patched `index`; reuse the original keys/frame-action pointers):
   * S2' <- sprite 2 (tracks: shape 6, sprite 1, **text 1 -> 14**), S5' <- sprite 5 (text 1 -> 14), S28' <- sprite 28 (text 1 -> 14), S30' <- sprite 30 (text 1 -> 14).
   * S29' <- sprite 29 (its sprite[2] -> S2'), S6' <- sprite 6 (its sprite[5] -> S5'; sprites 3,4 reused), S31 is reused unchanged.
   * Button record B' = clone of button 0 with states `(S28', S29', S30', 31)`, same handler pointer (ok/cursor) -> `grow_block(14,[B'])` = button **6**.
   * S7' <- sprite 7 with tracks `button[6]` and `sprite[S6']`; its frame actions `[(22<<16)|0, (A_new<<16)|14]` (new array, 8 bytes).
   * `grow_block(0, [S2', S5', S6', S7', S28', S29', S30'])` -> sprite indices 51..57. Patch the tracks' `index` fields to the new numbers (do the numbering first, then emit).
3. Action: new block-15 record whose code is a copy of action 23 with the string `screen_setting` replaced by `camera_setting` (a Push string; length bytes change, so rebuild the Push instead of patching: `96 <len16> 00 "camera_setting\0" 07 01 00 00 00 00 "_root\0"`... use `strb.dis` output as the template) -> `A_new`. Reuse actions 22 (stop) and 42/43 for the button.
4. Root sprite (sprite 0): new tracks array = old tracks with **one track inserted at its sorted position** (after the last track with start <= 4): `type 2, start 4, end 19, index S7', lim 16 (unused depth in this range), keys = copy of track 7's 3 keys with y = 288.2 (key + 0x14)`. Panel: change track 3's `index` 3 -> 14 (taller body), and in tracks 4 and 5 patch `y` (key +0x14) 278 -> 308 for keys 0..15 (frames 3..18). Update sprite 0's tracks ptr/count in the (moved) sprite array.
5. The click goes to label `CAMERA_SETTING`: add it (see (b)). For MENU_RETRY (19..35): panel needs a 164-high shape (clone shape 14: y 134/132/130/65 -> 164/162/160/80, bounds, item a/b = (188,160)); button y 318.2; corner keys y 338; depth 18.
   The cursor needs nothing else (node list is geometric, section 4).
6. If the button must be hidden in states without Screen Settings: those states simply do not get the track.

### (b) A new page with N labelled sliders
1. Labels: new label array (7 records, sorted: `CAMERA_SETTING` < `CONFIRM`), string appended, `+0x10/+0x14` of sprite 0 updated. Pick the page frames after the current end: label at frame L = 99 + 1 = 100, page tracks start at L-1, end at L+16 (=116). Header u16 at 0x20 and sprite 0 `+0x20` -> 116 (`nframes`).
2. Root frame actions (sprite 0 `+8` list, keep sorted by frame): `L -> new action G` (clone of action 12: `getsel`/`NavigateVertical()`/`sel = 0`; copy the bytes, they contain no offsets), `L+3 -> action 3 (stop)`, `L+15 -> action 3`.
3. Page tracks (clone of root tracks 25..31, start/end shifted, depth values reused from the originals since they do not overlap in time): panel shape (clone shape 14 with height 134 + 45*(N-2)), corner shapes (tracks like 4/5 with keys at the new bottom y), title text (text 7 clone: "Camera Settings"), OK/BACK sprite 23 (y shifted by 45*(N-2)), and **per slider i (0..N-1)**: a `sprite[25']` track at y = 211.85 + 45 i, depth 20+2i, name = new string (e.g. `CAMFOV\0`, len incl NUL) and a label text track (text clone with your label string) at y = slider y - 25.85, depth 19+2i. Keep exactly one track with `evflags 0x40` and `events [(0x40, 0)]` (the key handler, action 0) - copy it from BRIGHTNESS (+0xC = 0x40, +0x10/+0x14 -> the 8-byte event array).
4. Slider sprite: reuse sprite 25 as is if -5..+5 is right (the name comes from `this._name`). For another range clone sprite 25 (new tracks array), its frame-0 action 37 copied with the two `Push int -5` / `Push int 5` patched (type 7 int32 payloads at 0x8e75-ish, see dump), new action index in the clone's frame-action array.
5. **C side (not in the file)**: add the new names in `func_003C3238` (return 2..N+1) and extend `switch(which)` in RacePause__callFunction (SETVAL and DEFAULTVAL) to store/read your settings (the `Values` struct has spare `c`,`d` ints). Without this every new slider edits Contrast.
6. Entering the page: the Camera button's click action (a(3)) `_root.gotoAndPlay('camera_setting')`; leaving: the OK sprite's action 35 (`_root.gotoAndPlay(_root.topMenu)`) is reusable as is.

### Verification you can do offline
`py -3 strb.py check NEW.strb` (all pointers inside the file, only padding unclaimed), `dump NEW.strb` and diff against `pause_dump.txt`, `selftest`. In-game test is still required (place the file where the game's mods folder replaces `menu/common/pause.strb`).
