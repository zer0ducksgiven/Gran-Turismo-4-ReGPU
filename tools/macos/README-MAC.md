# Gran Turismo 4 ReGPU on a Mac

A native Apple Silicon build that draws with Metal, still a beta. It needs an M1 or newer Mac and macOS 14 or
later. So far it has only been run on one Mac, a MacBook Air M1 with macOS 27, so reports from others are welcome (the
launcher's Report a bug).

You also need your own Gran Turismo 4 disc image: USA (NTSC-U) version 1.01, SCUS-97328, as an `.iso` or a `.chd` made
from it. No game data is included.

## First run

The app isn't signed with an Apple developer account, so macOS blocks a downloaded copy until you allow it. This takes
one Terminal command, once.

1. Unzip `GT4-ReGPU-Mac-<version>.zip` and move the whole `GT4-ReGPU-Mac` folder to where you want to keep it. Your
   settings, memory cards and logs are kept in this folder.
2. Open Terminal (press Command+Space, type `Terminal`, press Return). Type this, with a space after it:

   ```
   xattr -dr com.apple.quarantine
   ```

   Then drag the `GT4-ReGPU-Mac` folder from Finder onto the Terminal window, which fills in where it is, and press
   Return. Drag the folder, not the app inside it. Terminal says nothing if it worked.
3. Open **GT4 ReGPU** in the folder. It asks for your disc image, what the game should look and feel like, and how you
   drive. Then press Play.

If macOS says the app is damaged, can't be opened, or can't be checked, step 2 hasn't been done for that folder.

Keep GT4 ReGPU inside its folder: it needs the files beside it. For the Dock, drag it there from the folder. For the
desktop, make an alias (right-click it, Make Alias).

## Updates

When there's a new version, **Update** lights up in the launcher. Close the game, open it and press **Download & install**. Your saves, settings and mods stay
as they are.

To do it by hand, make a copy of the `memcard` folder first. Unzip the new version somewhere else, open the new
`GT4-ReGPU-Mac` folder, select everything **inside** it, drag that into your old folder and choose Replace. Then do step 2
again. Don't drag the new folder itself over the old one: Finder would replace the whole folder and delete your saves.

## Playing

- **Speed:** with VSync on, races run at your screen's rate: 60 on most Macs, 120 on some MacBook Pros. With VSync off
  they run up to **Max FPS**, or as fast as your Mac can with no cap. Your screen still shows only its own rate. VSync on
  looks smoothest; off has less lag. If it's slow, lower **Internal resolution** (Options, Graphics, Advanced). On a MacBook Air M1, 2x holds 60 in most races.
- **The first start** takes several seconds longer than later ones, while the game's shaders are built for your Mac.
- **Full screen:** Option+Return, or Control+Command+F.
- **Frame rate counter:** F8 (Fn+F8 on most Mac keyboards).
- **Controllers:** made for Xbox and PlayStation controllers, by USB or Bluetooth, but these have had little testing on a
  Mac.

## Not on the Mac yet

Steering wheels, mouse control in the game's menus, texture packs, your own mp3 songs, GT7 tone
mapping, triple screens and VR.

Co-op is a beta on every system. Players on a Mac, Windows and Linux can play together if they all have the same version.
To play with someone on your own home network, macOS asks once whether GT4 ReGPU may reach devices on it: choose Allow. You
can change it later in System Settings, Privacy & Security, Local Network. Playing over the internet doesn't need it.

`licences` holds the licences of the libraries and code this version is built with.
