# Gran Turismo 4 ReGPU on a Mac

A native Apple Silicon build (M1 or newer, macOS 13 or later). It isn't signed by Apple, so macOS needs telling once
that it may run it.

## First run

1. Unzip `GT4-ReGPU-Mac-<version>.zip` and move the `GT4-ReGPU-Mac` folder where you want to keep it (your settings,
   memory cards and logs are kept in this folder).
2. Open Terminal and run this, dragging the folder onto the Terminal window to fill in its path:

   ```
   xattr -dr com.apple.quarantine <the GT4-ReGPU-Mac folder>
   ```

   Without it macOS says the app "is damaged" or runs the launcher from a temporary copy that can't find the game.
3. Open **GT4 ReGPU** in the folder, pick your own Gran Turismo 4 disc image (NTSC-U, SCUS-97328) on the Play page,
   and press Play.

## What works and what doesn't yet

- Works: the game, sound, Xbox and PlayStation controllers (DualSense trigger effects and rumble), the keyboard, the
  launcher's Play, Saves, Graphics, Enhancements, Mods, Settings and Report pages.
- Not on the Mac yet: wheels, Spec II, triple screens, VR, HDR, ray-traced shadows, Discord status, co-op.

Updates: download the new `GT4-ReGPU-Mac` zip from the release page and unpack it over this folder, then run the
`xattr` line again.
