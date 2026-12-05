# Steering wheels and force feedback: how GT4 does it, and the port's plan

Status: implemented. The virtual DFP is `src/hal/iop_lgdev.cpp`, the PC wheel is `src/host/wheel.cpp`
(DirectInput 8), and the launcher's Wheel tab sets it up.

- Verified with a scripted wheel (`GT4_WHEEL_FAKE`): GT4 drives a race from it, and steering, accelerator
  and brake all go the right way.
- Not yet tried on a real wheel's motor. If force feedback pushes away from the centre, the sign below is
  wrong.

## How GT4 talks to a wheel on the PS2

GT4 has no wheel code of its own. It links Logitech's PS2 SDK:

- On the IOP, it loads `usbd.irx` (Sony's USB stack) and then `lgdev.irx`. `lgdev.irx` is Logitech's
  driver, version string `liblgdev version 1.11.036, built on Jan 27 2005`.
- On the EE, the client side is `liblgdev`. It talks to the IOP through one SIF RPC server,
  **`0x046D046D`** (`0x046D` is Logitech's USB vendor ID).
- Every call passes the same 0x240-byte buffer both ways. The buffer is `D_00873F40`; the RPC client
  is `D_00873F00`.

The EE wrappers are in `third_party/gt4-decomp/src/libstream/unit_005547E8/func_00560AC0` through
`func_00561D10`. These are the RPC function numbers:

| fno | EE wrapper | Meaning (from the arguments) |
|---|---|---|
| 1 | `00560AC0(index, &info24)` | device info for USB slot `index` (0 or 1) |
| 2 | `00560B88(index, &handle)` | open |
| 3 | `00560C28(handle)` | close |
| 4 | `00560CA0(handle, prop, &value)` | get property. Prop `0x10005` returns the VID:PID; `0x046DC298` is a Driving Force Pro |
| 5 | `00560D50(handle, prop, value)` | set property. GT4 sets prop 4 = 1 on a DFP (900° mode) and prop 2 = 0 (probably the wheel's own centring spring off) |
| 6 | `00560DE8(handle, fmt, &pos24)` | read position, sync (and `00561820` async) |
| 7 | `00561040(handle, &forceId, &effect60)` | download (create) a force effect |
| 8 | `00561288(forceId)` | play an effect |
| 9 | `005613E0(forceId)` | stop an effect |
| 0xA | `00561538(forceId)` | destroy an effect |
| 0xD | `00561170(forceId, &effect60)` | update an effect's parameters |
| 0xE | `00560EC0(n, ...)` | read up to 4 devices at once (not called by GT4) |
| 0xF / 0x10 | `00561300` / `00561458(n, ids)` | play or stop up to 16 effects |
| 0xC | | version. The port already answers `0x010B2400` |
| 0x11 | `005615B0` | a 0x160-byte status snapshot |

The game's wheel layer is the rest of `unit_005547E8`, `func_00555050` to `func_005563F0`. It works
like this:

1. **Open.** `func_00555760` closes any open wheels, then walks USB slots 0 and 1 with fn 1, 2, 4
   and 5. For each wheel it creates three looping force effects (duration -1). Each effect is a
   0x3C-byte descriptor whose first word is the effect type:
   The descriptor is `{type, duration, delay, p0..p5, ...}`. These are the three effects:
   - **type 0, constant force**: p0 is the magnitude, -255..255; p1 is 90, a direction. During a race
     GT4 streams p0 between about -200 and +220. When the wheel is turned left the force is negative,
     which centres it, so positive pushes the wheel left (the DFP's convention).
   - **type 0x10, damper**: p2 and p3 are the coefficients, p4 and p5 the saturations, all 0..255. In a
     race GT4 sends 32, 32, 128, 255.
   - **type 7, centring spring**: p0 is the offset (±0x7FFF), p1 the deadband (0..0x10000), p2 and p3
     the coefficients, p4 and p5 the saturations. It is on at 128 in the menus and zeroed in races,
     where the constant force does the centring.
2. **Read.** Every frame, `func_00555678` reads the 24-byte position record with fn 6. `lgdev.irx`
   (disassembled from the disc) keeps the latest six records, already converted from the wheel's
   USB report:
   - `+0`: u16 type. 0 is a fresh sample, 1 repeats the last one, 0xFF means no device.
   - `+2`: eight 16-bit axes. The signed ones run -32767..32767, auto-calibrated; the pedals run
     0..65535.
   - `+0x12`: the hat.
   - `+0x14`: the 32 buttons.

   GT4 uses axis 0 (the wheel, negative is left), axis 1, axes 6 and 7 (accelerator and brake,
   0 is released), the hat and the buttons.
3. **Force updates.** The race code calls `func_00555AA0`, `00555C90`, `00555E18` and `00555F68`
   with enable flags, a strength and the spring or damper coefficients. Those calls queue
   commands; a wheel thread applies them with fn 0xD (update) and fn 8 (play).

Above that, the menus use the `GranTurismo4::OptionRaceInputGTForce` and `OptionRaceInputPortPS2`
classes. GT4 treats the wheel as a separate device beside the DualShock 2. A DFP (PID `C298`) gets
900° mode; any other Logitech PID is driven as a GT Force at about 200°.

### Before this work

The old stub in `src/hal/iop_cdvd.cpp` answered 0 (success) to every call. GT4 took that to mean a
wheel was plugged in, one that read all zeros and whose forces were thrown away. Now a missing wheel
fails fn 1 and fn 2, as an empty USB port does.

## Plan for modern wheels: Logitech, Thrustmaster, Fanatec, Simagic, Moza and others

Hook one level above the PS2 hardware: present GT4 with a **virtual Driving Force Pro** through
the `0x046D046D` server that is already in place, and drive it from any real PC wheel.

PCSX2 has to emulate the USB device itself: HID reports plus Logitech's "classic" force commands
(its usb-pad wheel code). The port instead swaps out `lgdev.irx` entirely, so it handles
liblgdev's calls one level up. That level is simpler: whole effects with their parameters, rather
than raw HID packets.

### Input

- Use **DirectInput 8** for both input and force feedback (`dinput8`, part of Windows).
  - Every brand's PC driver exposes its wheel this way: Logitech G-series, Thrustmaster T-series,
    Fanatec, Simagic, Moza, Simucube, Cammus and so on.
  - They all expose DirectInput force feedback through the HID PID standard: constant force,
    spring, damper and periodic effects.
  - Wine and Proton support it too.
  - SDL3's haptic API is a thin layer over DirectInput on Windows and covers fewer effect types,
    so it adds nothing.
- A new host module, `src/host/wheel.cpp`:
  - Enumerates game controllers that have force feedback (`DIDC_FORCEFEEDBACK`) and opens the
    chosen one with background, non-exclusive access. Force feedback needs exclusive access, taken
    while the window has focus.
  - Polls it at 250 Hz or more on its own thread.
  - Maps axes and buttons from the user's set-up:
    - steering;
    - throttle, brake and clutch, as separate or combined axes, each invertible;
    - deadzones and a curve;
    - wheel buttons to DS2 buttons (shift up and down, look back, and so on);
    - an H-shifter.
- **Steering range:** GT4 assumes a DFP turns 900°. Setting the actual lock is brand-specific
  (Logitech G Hub, Fanatec and Thrustmaster each have their own way), so the default is to scale
  in software. The `wheel_range` setting is the degrees the game's full lock maps onto. Tell users
  to set their driver to 900° or more.

### The virtual DFP (inside `LgDev()`)

- fn 1 and 2 report one device, but only when a wheel is configured and present. fn 4
  `0x10005` returns `0x046DC298`, so GT4 uses its DFP path and 900° mode.
- fn 6 fills the 24-byte position from `wheel.cpp`'s latest sample, in the exact layout
  `lgdev.irx` uses. Step 1 below pins that layout down.
- fn 7, D, 8, 9, A, F and 0x10 keep a table of up to 16 effects. Each Logitech effect becomes a
  DirectInput effect:

  | GT4 / liblgdev | DirectInput | Notes |
  |---|---|---|
  | type 0 (constant) | `GUID_ConstantForce` | magnitude scaled to ±10000 times the overall gain |
  | type 7 (spring) | `GUID_Spring` | offset, positive and negative coefficients, deadband |
  | type 0x10 (damper) | `GUID_Damper` | coefficients |
  | periodic types, if any are seen | `GUID_Sine`, etc. | kerbs and rumble strips |

  Updates (fn 0xD) call `IDirectInputEffect::SetParameters` with
  `DIEP_TYPESPECIFICPARAMS | DIEP_NODOWNLOAD`, then download in a batch on the wheel thread. That
  keeps the game thread free of driver latency.

### Settings

`gt4.ini`, plus a new Wheel page in the launcher's Controls tab:

- `wheel = auto | off | <device GUID or name>`
- `wheel_range = 900`
- `ffb_gain`, plus separate `ffb_spring`, `ffb_damper` and `ffb_constant` gains
- `wheel_deadzone`
- the pedal axes, with `pedals_combined` and per-axis invert
- `wheel_buttons` mapping

The launcher's Wheel tab has these controls:
- the wheel picker, which comes from `gt4pc --wheel-probe <file>` (DirectInput's list, as JSON);
- rotation and deadzone sliders;
- a Detect button for each pedal and for the steering. It runs `gt4pc --wheel-probe <file> 4`, which
  reports the axis that moved furthest in 4 seconds, with the way it moved;
- sliders for the four force strengths.

### Testing

- `GT4_WHEEL_FAKE="t:steer,throttle,brake;..."` scripts a wheel; times are seconds from the first
  read, steer is -1..1 and the pedals 0..1. `GT4_WHEEL_TRACE=1` logs every effect update.
- Use them with `GT4_DIRECT_RACE=tsukuba` and no `GT4_AUTODRIVE`. The car then drives from the
  script alone.

### Still open

- Testing on real wheels: whether the force sign, the strength and the brands' pedal axes are
  right.
- Hot plugging. GT4 looks for wheels once, at boot, so plug the wheel in before starting.
- GT4's DFP button numbering against DirectInput's. Buttons pass straight through (DirectInput
  button n is liblgdev bit n), so a wheel's buttons may land on different DFP buttons.

### Risks

- Some wheels need their vendor app running for force feedback, notably Fanatec and Simagic. That
  needs a line in the README.
- Direct-drive bases are very strong. Start `ffb_gain` low (about 50%) and clamp the spring
  coefficient.
- GT4's force model was tuned for the DFP's weak motor. Expect to scale it per wheel; that is why
  the per-effect gains exist.
