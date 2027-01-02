using System.Diagnostics;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace GT4Launcher;

/// <summary>
/// Where things are. The install is the folder holding gt4pc.exe (a release: the launcher in a folder beside it or
/// in the same folder), or in a development tree the folder above build\Release\gt4pc.exe. GT4_LAUNCHER_EXE points at
/// another gt4pc.exe (test runs against a copy).
/// </summary>
public static class Paths
{
    public static readonly string Exe = FindExe();
    /// <summary>The install folder: updates unpack here (their paths are relative to it).</summary>
    public static readonly string Root = FindRoot();
    public static string GameDir => Path.GetDirectoryName(Exe)!;
    /// <summary>gt4.ini, beside gt4pc.exe (src/host/settings.cpp).</summary>
    public static string SettingsFile => Path.Combine(GameDir, "gt4.ini");
    /// <summary>The memory card folders (src/hal/iop_mc.cpp: memcard\port0 beside gt4pc.exe).</summary>
    public static string MemoryCard => Path.Combine(GameDir, "memcard");
    /// <summary>Texture packs made for PCSX2 (src/hal/texpack.h).</summary>
    public static string Textures => Path.Combine(GameDir, "textures");
    /// <summary>Extra menu songs (src/hal/music_pack.h); Gt2Music.cs makes some.</summary>
    public static string Music => Path.Combine(GameDir, "music");
    /// <summary>The player's own MIDI files (src/hal/music_pack.h).</summary>
    public static string Midi => Path.Combine(GameDir, "midi");
    /// <summary>The player's own mp3 songs for the Jukebox (src/hal/mp3_music.h).</summary>
    public static string Mp3 => Path.Combine(GameDir, "mp3");
    /// <summary>Files in place of the disc's GT4.VOL files, by the same paths (src/hal/disc_volume.h).</summary>
    public static string Mods => Path.Combine(GameDir, "mods");
    public static string Log => Path.Combine(GameDir, "gt4.log");
    /// <summary>Linux: what Proton or Wine said while the game ran (the game's own log is gt4.log).</summary>
    public static string RunnerLog => Path.Combine(GameDir, "proton.log");
    /// <summary>Linux: the Proton prefix the game runs in (GT4_COMPATDATA, else GT4_LINUX_HOME or ~/.gt4-linux, then
    /// compatdata; as play.sh picks it). Nothing of the player's is in it: the cards, gt4.ini and logs stay beside gt4pc.exe.</summary>
    public static string CompatData =>
        Environment.GetEnvironmentVariable("GT4_COMPATDATA") is { Length: > 0 } c ? c
        : Path.Combine(Environment.GetEnvironmentVariable("GT4_LINUX_HOME") is { Length: > 0 } h ? h
            : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".gt4-linux"), "compatdata");

    /// <summary>The game's file name: gt4pc.exe, or on macOS the native gt4pc.</summary>
    public static string ExeName => OperatingSystem.IsMacOS() ? "gt4pc" : "gt4pc.exe"; // (a property: Exe, above, is set first)

    static string FindExe()
    {
        var env = Environment.GetEnvironmentVariable("GT4_LAUNCHER_EXE");
        if (!string.IsNullOrEmpty(env)) return Path.GetFullPath(env);
        if (Misplaced.InstallAbove() is { } above) return Path.Combine(above, "gt4pc.exe");
        // (macOS: the launcher is GT4 ReGPU.app/Contents/MacOS in the game's folder, so this walks up out of the app)
        for (var dir = new DirectoryInfo(AppContext.BaseDirectory); dir is not null; dir = dir.Parent)
        {
            if (File.Exists(Path.Combine(dir.FullName, ExeName))) return Path.Combine(dir.FullName, ExeName);
            var dev = Path.Combine(dir.FullName, "build", "Release", ExeName);
            if (File.Exists(dev)) return dev;
        }
        return Path.Combine(Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..")), ExeName);
    }

    static string FindRoot()
    {
        var dir = Path.GetDirectoryName(Exe)!;
        // build\Release\gt4pc.exe: the tree it was built in
        var parent = Directory.GetParent(dir);
        if (parent is not null && string.Equals(Path.GetFileName(dir), "Release", StringComparison.OrdinalIgnoreCase)
            && string.Equals(parent.Name, "build", StringComparison.OrdinalIgnoreCase))
            return parent.Parent?.FullName ?? dir;
        return dir;
    }
}

/// <summary>
/// gt4.ini, the file gt4pc.exe reads at start (src/host/settings.cpp: key = value, '#' comments). The launcher
/// changes only the keys it shows, in place: comments, other keys and the order stay as they are.
/// </summary>
public sealed class GameSettings
{
    // The game's defaults (src/host/settings.h) when a key isn't in the file.
    public string Profile { get; set; } = "enhanced";
    public bool LookCamera { get; set; } = true;
    /// <summary>The career Play starts: "campaign id/slot", or "" for the disc's GT Mode (last_campaign; Campaigns.cs).</summary>
    public string LastCampaign { get; set; } = "";
    public bool NativeLines { get; set; } = true;
    public bool SharpTextures { get; set; }
    public bool RtReflections { get; set; }
    public bool RtCarShadows { get; set; }
    public int Msaa { get; set; }
    public double SceneLines { get; set; } = 1;
    public string Resolution { get; set; } = "1920x1080";
    public bool Fullscreen { get; set; }
    public bool Vsync { get; set; } = true;
    public int MaxFps { get; set; }
    public int MenuFps { get; set; } = 180;
    public bool FrameInterpolation { get; set; }
    /// <summary>Race physics steps a second: 60 (the PS2's) or a multiple up to 960 (physics_hz, src/host/settings.h).</summary>
    public int PhysicsHz { get; set; } = 360;
    public string Aspect { get; set; } = "native";
    public double RenderScale { get; set; } = 0; // (0: native, the window's own resolution, as the game takes it)
    public bool Clarity { get; set; } = true;
    /// <summary>Graphics, Older renderer: races drawn as up to 0.7.3 (old_renderer; src/host/old_renderer.cpp).</summary>
    public bool OldRenderer { get; set; }
    /// <summary>Settings, Legacy (only where it is installed): shows the Spec II tab (the old Spec II build, no longer supported; Z-tune replaces it).</summary>
    public bool LegacySpecII { get; set; }
    /// <summary>Sound, This launcher: how loud its menu music and its sounds are, 0 to 100 (launcher_music, launcher_sounds).</summary>
    public int LauncherMusic { get; set; } = 60;
    public int LauncherSounds { get; set; } = 80;
    /// <summary>Options, This launcher: auto (the whole screen in Steam's Big Picture and on a Steam Deck), full or window (launcher_window).</summary>
    public string LauncherWindow { get; set; } = "auto";
    /// <summary>The questions of the first start have been answered (launcher_setup).</summary>
    public bool LauncherSetup { get; set; }
    /// <summary>The cockpit view's 3D interiors come with Z-tune by themselves (Downloads.cs), until the player stops or removes them (launcher_interiors).</summary>
    public bool WantInteriors { get; set; } = true;
    /// <summary>... and the pictures of the used cars with Rygar Edition (launcher_car_photos).</summary>
    public bool WantCarPhotos { get; set; } = true;
    /// <summary>The last reset of everyone's settings this file has had (settings_reset; ResetOnce), and what the page
    /// still has to say at its start, "reset" (launcher_notice).</summary>
    public int SettingsReset { get; set; } = Resets;
    public string LauncherNotice { get; set; } = "";
    public bool TexturePacks { get; set; } = true;
    /// <summary>Graphics, Car detail: how far away race cars keep their detailed models (car_detail; src/host/settings.h).</summary>
    public string CarDetail { get; set; } = "high";
    public bool Ultrawide { get; set; } = true;
    public bool Deflicker { get; set; }
    public bool PerfOverlay { get; set; }
    /// <summary>Graphics, GT7 tone mapping (tonemap, src/host/tonemap.h).</summary>
    public bool Tonemap { get; set; }
    /// <summary>Enhancements, Trigger effects: a DualSense's triggers in races (trigger_effects; src/host/settings.h).</summary>
    public bool TriggerEffects { get; set; } = true;
    /// <summary>Enhancements, Controller: it works while another window is in front (controller_background).</summary>
    public bool ControllerBackground { get; set; } = true;
    /// <summary>Enhancements, Turn showroom cars: the right stick turns the car on show in the dealerships, the garage and Arcade (showroom_rotate).</summary>
    public bool ShowroomRotate { get; set; } = true;
    /// <summary>Enhancements, Controller: the sticks' deadzones, % of their travel; -1 is each controller's usual one
    /// (stick_deadzone_left / _right = auto | 0..50).</summary>
    public double StickDeadzoneLeft { get; set; } = -1;
    public double StickDeadzoneRight { get; set; } = -1;
    /// <summary>Enhancements, Clear sound: sound_filter = clear; off, ps2 (src/host/settings.h, clearSound).</summary>
    public bool ClearSound { get; set; } = true;
    /// <summary>Enhancements, Sharp UI: the race HUD redrawn by hand (sharp_ui; src/host/settings.h, sharpHud).</summary>
    public bool SharpUi { get; set; } = true;
    /// <summary>The older upscaler, not on any page now (kept as the file has it): off, 1080p or 1440p (src/host/settings.h, uiUpscale).</summary>
    public string UiUpscale { get; set; } = "off";
    /// <summary>The upscaler's PC font, not on any page now: an installed font family or a font file; empty: the game's own lettering (uiFont).</summary>
    public string UiFont { get; set; } = Options.BundledFont;
    /// <summary>Enhancements, GT3 style camera: GT4's own chase view follows the car as loosely as GT3's did (gt3_camera).</summary>
    public bool Gt3Camera { get; set; }
    /// <summary>Enhancements, Ultracam: the chase camera in the change-view cycle (chase_camera; its own settings,
    /// chase_*, are set in the game's race pause menu and kept as they are here).</summary>
    public bool ChaseCamera { get; set; } = true;
    /// <summary>Enhancements, Extended Grid: the cars on the grid in every race (grid_cars; 6 is GT4's own grid).</summary>
    public int GridCars { get; set; } = 6;
    /// <summary>Enhancements, Extended Grid: GT Mode events and championships run this many times their laps (lap_multiplier; 1 is GT4's own).</summary>
    public double LapMultiplier { get; set; } = 1;
    /// <summary>Enhancements, race options: how ordinary races start, original, rolling or standing (start_type).</summary>
    public string StartType { get; set; } = "original";
    /// <summary>The computer's drivers: auto (the port's own with Rygar Edition), modern or original (ai_drivers).</summary>
    public string AiDrivers { get; set; } = "auto";
    /// <summary>How fast the port's own drivers are, in percent of what the event asks of them (ai_strength).</summary>
    public int AiStrength { get; set; } = 100;
    /// <summary>Enhancements, race options: missions that hold the player's car run that wait at speed (skip_mission_wait).</summary>
    public bool SkipMissionWait { get; set; }
    /// <summary>What the controller's buttons do in a race (pad_layout; pad_buttons for custom), and the wheel's (wheel_buttons).
    /// Empty: whatever the save has. The game gives them to every save it starts or loads, and writes here what is
    /// changed on its own Controller page (src/hal/pad_layout.cpp).</summary>
    public string PadLayout { get; set; } = "";
    public string PadButtons { get; set; } = "";
    public string WheelButtons { get; set; } = "";
    /// <summary>Enhancements, race options: ASM and TCS in every race and in the garage's cars, original (each car's own), tcs or off (driving_aids).</summary>
    public string DrivingAids { get; set; } = "original";
    /// <summary>Enhancements, Co-op: GT Mode's events shared with friends, from a place on the World Map (coop).</summary>
    public bool Coop { get; set; } = true;
    /// <summary>Z-tune's car damage also acts on driving (damage_driving); damage itself is the feature car_damage.</summary>
    public bool DamageDriving { get; set; }
    /// <summary>Z-tune's cockpit view: its mirrors show the road behind, off, on or follow (cockpit_mirrors).</summary>
    public string CockpitMirrors { get; set; } = "off";
    /// <summary>Enhancements, race gauge: the chase view's revs, gear and speed, GT4's own or another (race_gauge).</summary>
    public string RaceGauge { get; set; } = "original";
    /// <summary>Wheel page: the steering wheel (wheel = auto | off | part of its name) and its set-up, wheel_* and ffb_*
    /// (src/host/settings.h, WheelSettings).</summary>
    public string Wheel { get; set; } = "auto";
    public double WheelRotation { get; set; } = 900;
    public double WheelDeadzone { get; set; }
    public string WheelSteer { get; set; } = "x";
    public string WheelThrottle { get; set; } = "";
    public string WheelBrake { get; set; } = "";
    public string WheelClutch { get; set; } = "";
    public double FfbGain { get; set; } = 50;
    public double FfbSpring { get; set; } = 100;
    public double FfbDamper { get; set; } = 100;
    public double FfbConstant { get; set; } = 100;
    public bool FfbInvert { get; set; }
    /// <summary>Enhancements, Vspec (vspec) and its randomizer: the events' prize cars and tracks, dealt out by a seed,
    /// any text (random_prizes, random_tracks, random_seed; src/host/settings.h).</summary>
    public bool Vspec { get; set; }
    /// <summary>Z-tune tab, Features: the features turned off, comma-separated keys (evo_off; src/hal/vspec_features.h).</summary>
    public string EvoOff { get; set; } = "";
    /// <summary>The features that are off at first, turned on (evo_on).</summary>
    public string EvoOn { get; set; } = "";
    /// <summary>Mods tab, Built in: Rygar Edition (rygar), its features turned off (rygar_off) and its options (rygar_&lt;key&gt;;
    /// src/hal/rygar/features.h). An option at its normal value has no line.</summary>
    public bool Rygar { get; set; }
    public bool RygarWarningSeen { get; set; }
    public string RygarOff { get; set; } = "";
    /// <summary>Its features that are off as shipped and turned on (rygar_on).</summary>
    public string RygarOn { get; set; } = "";
    public Dictionary<string, string> RygarValues { get; set; } = [];
    /// <summary>Z-tune tab, Spec II content: the game reads the checked Spec II disc image (specii_image; use_specii_image keeps the switch).</summary>
    public bool UseSpecIIImage { get; set; }
    /// <summary>Sound, Soundtrack: usa, the disc's own music, or europe, the European disc's (soundtrack), and that disc's
    /// image (europe_disc; picked with europe.pick only).</summary>
    public string Soundtrack { get; set; } = "usa";
    public string EuropeDisc { get; set; } = "";
    /// <summary>With the image: recorded engines are Spec II's (specii_sounds).</summary>
    public bool SpecIISounds { get; set; } = true;
    /// <summary>With the image: GT4's own events as Spec II changed them (specii_event_changes).</summary>
    public bool SpecIIEventChanges { get; set; } = true;
    public bool RandomPrizes { get; set; }
    public bool RandomTracks { get; set; }
    public string RandomSeed { get; set; } = "";
    /// <summary>The Triple screens tab (src/hal/triple.h). Triple screen is on only for runs started there (GT4_TRIPLE,
    /// GT4_RESOLUTION, GT4_FULLSCREEN for that run; gt4.ini keeps triple = false): its window (resolution "same" = the
    /// Graphics tab's; normally the three screens together) and the layout the game reads (triple_*).</summary>
    public string TripleResolution { get; set; } = "same";
    public bool TripleFullscreen { get; set; } = true;
    public string TripleMode { get; set; } = "auto";
    public double TripleFov { get; set; }
    public double TripleDiag { get; set; } = 27;
    public double TripleDist { get; set; } = 60;
    public double TripleBezelMm { get; set; }
    public double TripleGapMm { get; set; }
    public double TripleAngleLeft { get; set; }
    public double TripleAngleRight { get; set; }
    public double TripleCarSize { get; set; } = 100;
    /// <summary>Telemetry out (src/hal/telemetry.cpp): Forza Data Out packets over UDP, for SimHub.</summary>
    public bool Telemetry { get; set; }
    public string TelemetryTarget { get; set; } = "127.0.0.1:5300";
    public string TelemetryFormat { get; set; } = "fm7";
    /// <summary>Discord status (src/host/discord.cpp): what the player is doing, shown under their name in Discord.</summary>
    public bool DiscordStatus { get; set; } = true;
    /// <summary>The VR tab (src/host/xr.h): likewise on only for runs started there (GT4_VR, GT4_RESOLUTION; gt4.ini keeps
    /// vr = off). Mode stereo or screen; the desktop window's resolution; vr_* (the virtual screen, eye distance, eye scale).</summary>
    public string VrMode { get; set; } = "stereo";
    public string VrResolution { get; set; } = "same";
    public double VrScreenWidth { get; set; } = 2.2;
    public double VrScreenDistance { get; set; } = 2.5;
    public double VrIpd { get; set; }
    public double VrEyeScale { get; set; } = 1;
    public double VrHudDistance { get; set; } = 1.5;
    public double VrHudSize { get; set; } = 50;
    public string Disc { get; set; } = "";
    /// <summary>The memory card played: a folder in memcard (memory_card; empty: port0). Picked on the Saves page.</summary>
    public string MemoryCard { get; set; } = "";

    static bool Bool(string v) => v is "1" or "true" or "yes" or "on";
    static double Num(string v, double lo, double hi, double def) =>
        double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out var d) ? Math.Clamp(d, lo, hi) : def;
    static string Axis(string v) => Options.WheelAxes.Contains(v) ? v : "";
    static string N(double v) => v.ToString("0.##", CultureInfo.InvariantCulture);

    public static GameSettings ForProfile(string name) => name switch
    {
        "original" or "original_hd" => new()
        {
            Profile = name, NativeLines = name == "original_hd", RenderScale = name == "original" ? 1 : 0,
            PhysicsHz = 60, MenuFps = 60, Aspect = "4:3", CarDetail = "original",
            SharpUi = false, Ultrawide = false, TexturePacks = false, Clarity = false, Deflicker = true,
            ClearSound = false, TriggerEffects = false, LookCamera = false, ShowroomRotate = false, ChaseCamera = false
        },
        _ => new()
    };

    // Only these properties are replaced when applying a preset. Leave display
    // mode, bindings, wheel, saves, disc, race rules and connectivity alone.
    public static object ProfilePatch(string name)
    {
        var s = ForProfile(name);
        return new
        {
            s.Profile, s.PhysicsHz, s.MenuFps, s.FrameInterpolation, s.Aspect, s.RenderScale, s.NativeLines, s.SceneLines,
            s.Clarity, s.SharpTextures, s.Msaa, s.TexturePacks, s.CarDetail, s.RtReflections, s.RtCarShadows, s.Ultrawide, s.Deflicker,
            s.Tonemap, s.SharpUi, s.UiUpscale,
            s.ClearSound, s.TriggerEffects, s.ShowroomRotate, s.LookCamera, s.Gt3Camera, s.ChaseCamera
        };
    }

    /// <summary>What a player chooses at the start, and later in Options: a preset of the picture and feel, with Z-tune or
    /// without. Like a preset it sets only these; everything else stays the player's, mods and Rygar Edition among it.</summary>
    public static readonly (string Key, string Profile, bool Vspec)[] Experiences =
        [("original", "original", false), ("original_hd", "original_hd", false), ("enhanced", "enhanced", false), ("ztune", "enhanced", true)];
    public static JsonObject ExperiencePatch(string key, JsonSerializerOptions json)
    {
        var x = Experiences.First(e => e.Key == key);
        var patch = JsonSerializer.SerializeToNode(ProfilePatch(x.Profile), json)!.AsObject();
        patch["vspec"] = x.Vspec;
        return patch;
    }

    /// <summary>
    /// The page's settings, to be saved: what was changed there since it was last given them (its "shown"). Everything
    /// else is as gt4.ini has it now: the game writes there too, when something is changed on its own pages, and an
    /// open launcher put the old value back.
    /// </summary>
    public static GameSettings FromPage(JsonNode? page, JsonSerializerOptions json, string? file = null)
    {
        var settings = page?["settings"] as JsonObject ?? throw new ArgumentException("No settings.");
        var on = Load(file);
        if (page["shown"] is JsonObject shown)
        {
            var now = JsonSerializer.SerializeToNode(on, json)!.AsObject();
            foreach (var (key, value) in settings)
                if (!JsonNode.DeepEquals(value, shown[key])) now[key] = value?.DeepClone();
            settings = now;
        }
        var s = settings.Deserialize<GameSettings>(json) ?? throw new ArgumentException("No settings.");
        s.Disc = on.Disc; // picked with disc.pick only
        s.EuropeDisc = on.EuropeDisc; // and with europe.pick
        s.MemoryCard = on.MemoryCard; // picked on the Saves page only
        s.LastCampaign = on.LastCampaign; // picked on the Campaigns page only
        s.SettingsReset = on.SettingsReset; // ResetOnce's only
        return s;
    }

    /// <summary>How many times everyone's settings have been reset (settings_reset). 1: with the lighting, ray tracing and
    /// HDR options taken out (Retired).</summary>
    public const int Resets = 1;
    /// <summary>Options the launcher had and the game no longer takes from gt4.ini (src/host/settings.cpp): Save takes their lines out.</summary>
    static readonly HashSet<string> Retired =
        ["hdr", "hdr_peak", "hdr_highlights", "hdr_paper_white", "vibrance", "wide_gamut", "ss_lighting", "ss_lighting_strength", "ss_lighting_radius",
         "ss_shadows", "paint_coat", "rt_shadows"];

    /// <summary>Settings from before the last reset go back to what their preset has, once, and the page says so at its
    /// start. As with a preset: the display, saves, disc, controls, wheel, mods and race rules stay the player's. The file as
    /// it was is kept beside it (gt4.ini.before-reset). True when there was something to reset.</summary>
    public static bool ResetOnce(JsonSerializerOptions json, string? file = null)
    {
        file ??= Paths.SettingsFile;
        var was = Load(file);
        if (was.SettingsReset >= Resets) return false;
        File.Copy(file, file + ".before-reset", true);
        var now = JsonSerializer.SerializeToNode(was, json)!.AsObject();
        foreach (var (key, value) in JsonSerializer.SerializeToNode(ProfilePatch(was.Profile), json)!.AsObject()) now[key] = value?.DeepClone();
        var s = now.Deserialize<GameSettings>(json)!;
        s.SettingsReset = Resets;
        s.LauncherNotice = "reset";
        s.Save(file);
        return true;
    }

    /// <summary>gt4.ini, or another game's (Spec II's, beside gt4pc-specii.exe).</summary>
    public static GameSettings Load(string? file = null)
    {
        var entries = Read(file ?? Paths.SettingsFile);
        var profile = entries.LastOrDefault(k => k.Key == "profile").Value;
        int.TryParse(entries.LastOrDefault(k => k.Key == "settings_version").Value, out var version);
        bool legacy = profile is not ("original" or "original_hd" or "enhanced") && version < 4 &&
            (version > 0 || entries.Any(k => k.Key is not ("disc" or "memory_card" or "settings_version" or "profile")));
        var s = ForProfile(profile ?? "enhanced");
        // settings from before the first start's questions (no launcher_setup among them): a player who has been here before
        s.LauncherSetup = entries.Any(k => k.Key is not ("disc" or "memory_card" or "settings_version" or "profile"));
        s.SettingsReset = s.LauncherSetup ? 0 : Resets; // (nothing chosen yet: nothing to reset)
        string w = "1920", h = "1080";
        bool sawRygarWarning = false;
        foreach (var (k, v) in entries)
            switch (k)
            {
                case "look_camera": s.LookCamera = Bool(v); break;
                case "native_lines": s.NativeLines = Bool(v); break;
                case "sharp_textures": s.SharpTextures = Bool(v); break;
                case "rt_reflections": s.RtReflections = Bool(v); break;
                case "rt_car_shadows": s.RtCarShadows = Bool(v); break;
                case "msaa": s.Msaa = int.TryParse(v, out var samples) ? Math.Clamp(samples, 0, 8) : 0; break;
                case "scene_lines": s.SceneLines = Num(v, 1, 2, 1); break;
                case "width": w = v; break;
                case "height": h = v; break;
                case "fullscreen": s.Fullscreen = Bool(v); break;
                case "vsync": s.Vsync = Bool(v); break;
                case "max_fps": s.MaxFps = int.TryParse(v, out var f) ? Math.Max(0, f) : 0; break;
                case "menu_fps": s.MenuFps = Options.MenuFpsOf(v); break;
                case "frame_interpolation": s.FrameInterpolation = Bool(v); break;
                case "physics_hz": s.PhysicsHz = Options.PhysicsHzOf(v); break;
                case "aspect": s.Aspect = v is "16:9" or "4:3" ? v : "native"; break;
                case "render_scale":
                    s.RenderScale = Options.RenderScaleOf(v);
                    break;
                case "clarity": s.Clarity = Bool(v); break;
                case "old_renderer": s.OldRenderer = Bool(v); break;
                case "legacy_specii": s.LegacySpecII = Bool(v); break;
                case "launcher_music": s.LauncherMusic = (int)Num(v, 0, 100, 60); break;
                case "launcher_sounds": s.LauncherSounds = (int)Num(v, 0, 100, 80); break;
                case "launcher_window": s.LauncherWindow = v is "full" or "window" ? v : "auto"; break;
                case "launcher_setup": s.LauncherSetup = Bool(v); break;
                case "launcher_interiors": s.WantInteriors = Bool(v); break;
                case "launcher_car_photos": s.WantCarPhotos = Bool(v); break;
                case "settings_reset": s.SettingsReset = int.TryParse(v, out var had) ? had : 0; break;
                case "launcher_notice": s.LauncherNotice = v == "reset" ? v : ""; break;
                case "texture_packs": s.TexturePacks = Bool(v); break;
                case "car_detail": s.CarDetail = Options.CarDetailOf(v); break;
                case "ultrawide": s.Ultrawide = Bool(v); break;
                case "deflicker": s.Deflicker = Bool(v); break;
                case "perf_overlay": s.PerfOverlay = Bool(v); break;
                case "tonemap": s.Tonemap = Bool(v); break;
                case "trigger_effects": s.TriggerEffects = Bool(v); break;
                case "controller_background": s.ControllerBackground = Bool(v); break;
                case "showroom_rotate": s.ShowroomRotate = Bool(v); break;
                case "stick_deadzone_left": s.StickDeadzoneLeft = Num(v, 0, 50, -1); break;
                case "stick_deadzone_right": s.StickDeadzoneRight = Num(v, 0, 50, -1); break;
                case "sound_filter": s.ClearSound = v == "clear"; break;
                case "sharp_ui": s.SharpUi = Bool(v); break;
                case "ui_upscale": s.UiUpscale = Options.UiUpscaleOf(v); break;
                case "ui_font": s.UiFont = v; break;
                case "gt3_camera": s.Gt3Camera = Bool(v); break;
                case "chase_camera": s.ChaseCamera = Bool(v); break;
                case "coop": s.Coop = Bool(v); break;
                case "race_gauge": s.RaceGauge = Options.RaceGaugeOf(v); break;
                case "grid_cars": s.GridCars = (int)Num(v, 6, Options.GridCarsMax, 6); break;
                case "lap_multiplier": s.LapMultiplier = Num(v, 1, Options.LapMultiplierMax, 1); break;
                case "start_type": s.StartType = Options.OneOf(Options.StartTypes, v); break;
                case "ai_drivers": s.AiDrivers = Options.OneOf(Options.AiDrivers, v); break;
                case "ai_strength": s.AiStrength = (int)Num(v, 80, 110, 100); break;
                case "skip_mission_wait": s.SkipMissionWait = Bool(v); break;
                case "damage_driving": s.DamageDriving = Bool(v); break;
                case "cockpit_mirrors": s.CockpitMirrors = v == "follow" ? v : Bool(v) ? "on" : "off"; break;
                case "pad_layout": s.PadLayout = Options.LayoutOf(v); break;
                case "pad_buttons": s.PadButtons = Options.ButtonsOf(v); break;
                case "wheel_buttons": s.WheelButtons = Options.ButtonsOf(v); break;
                case "driving_aids": s.DrivingAids = Options.OneOf(Options.DrivingAids, v); break;
                case "wheel": s.Wheel = v; break;
                case "wheel_rotation": s.WheelRotation = Num(v, 90, 2520, 900); break;
                case "wheel_deadzone": s.WheelDeadzone = Num(v, 0, 20, 0); break;
                case "wheel_steer": s.WheelSteer = v; break;
                case "wheel_throttle": s.WheelThrottle = v; break;
                case "wheel_brake": s.WheelBrake = v; break;
                case "wheel_clutch": s.WheelClutch = v; break;
                case "ffb_gain": s.FfbGain = Num(v, 0, 100, 50); break;
                case "ffb_spring": s.FfbSpring = Num(v, 0, 200, 100); break;
                case "ffb_damper": s.FfbDamper = Num(v, 0, 200, 100); break;
                case "ffb_constant": s.FfbConstant = Num(v, 0, 200, 100); break;
                case "ffb_invert": s.FfbInvert = Bool(v); break;
                case "vspec": s.Vspec = Bool(v); break;
                case "evo_off": s.EvoOff = EvoOffOf(v); break;
                case "evo_on": s.EvoOn = EvoOffOf(v); break;
                case "rygar": s.Rygar = Bool(v); break;
                case "rygar_warning_seen": s.RygarWarningSeen = Bool(v); sawRygarWarning = true; break;
                case "rygar_off": s.RygarOff = EvoOffOf(v); break;
                case "rygar_on": s.RygarOn = EvoOffOf(v); break;
                case var o when o.StartsWith("rygar_") && ModuleValue(o, v): s.RygarValues[o["rygar_".Length..]] = v; break;
                case "use_specii_image": s.UseSpecIIImage = Bool(v); break;
                case "soundtrack": s.Soundtrack = v == "europe" ? "europe" : "usa"; break;
                case "europe_disc": s.EuropeDisc = v; break;
                case "specii_sounds": s.SpecIISounds = Bool(v); break;
                case "specii_event_changes": s.SpecIIEventChanges = Bool(v); break;
                case "random_prizes": s.RandomPrizes = Bool(v); break;
                case "random_tracks": s.RandomTracks = Bool(v); break;
                case "random_seed": s.RandomSeed = Options.SeedOf(v); break;
                case "triple_resolution": s.TripleResolution = RunResolution(v); break;
                case "triple_fullscreen": s.TripleFullscreen = Bool(v); break;
                case "triple_mode": s.TripleMode = v == "physical" ? "physical" : "auto"; break;
                case "triple_fov": s.TripleFov = Num(v, 0, 150, 0); break;
                case "triple_diag": s.TripleDiag = Num(v, 10, 100, 27); break;
                case "triple_dist": s.TripleDist = Num(v, 20, 300, 60); break;
                case "triple_bezel_mm": s.TripleBezelMm = Num(v, 0, 100, 0); break;
                case "triple_car_size": s.TripleCarSize = Num(v, 0, 100, 100); break;
                case "telemetry": s.Telemetry = Bool(v); break;
                case "discord_status": s.DiscordStatus = Bool(v); break;
                case "telemetry_target": if (TelemetryTargetOf(v) is { } tt) s.TelemetryTarget = tt; break;
                case "telemetry_format": s.TelemetryFormat = v is "horizon" or "fh" or "fh4" or "fh5" ? "horizon" : "fm7"; break;
                case "triple_gap_mm": s.TripleGapMm = Num(v, 0, 300, 0); break;
                case "triple_angle_left": s.TripleAngleLeft = Num(v, 0, 89, 0); break;
                case "triple_angle_right": s.TripleAngleRight = Num(v, 0, 89, 0); break;
                case "vr_mode": s.VrMode = v == "screen" ? "screen" : "stereo"; break;
                case "vr_resolution": s.VrResolution = RunResolution(v); break;
                case "vr_screen_width": s.VrScreenWidth = Num(v, 0.5, 10, 2.2); break;
                case "vr_screen_distance": s.VrScreenDistance = Num(v, 0.5, 20, 2.5); break;
                case "vr_ipd": s.VrIpd = Num(v, 0, 80, 0); break;
                case "vr_eye_scale": s.VrEyeScale = Num(v, 0.5, 2, 1); break;
                case "vr_hud_distance": s.VrHudDistance = Num(v, 0.3, 20, 1.5); break;
                case "vr_hud_size": s.VrHudSize = Num(v, 15, 100, 50); break;
                case "disc": s.Disc = DiscFrom(v, file ?? Paths.SettingsFile); break;
                case "memory_card": s.MemoryCard = v; break;
                case "last_campaign": s.LastCampaign = v; break;
            }
        // before settings_version 2 the defaults were 60 Hz physics with high frame rate races (written out
        // by the launcher): such a file takes the new defaults, 360 Hz and uncapped races (as the game does)
        if (legacy && version < 2)
        {
            if (s.PhysicsHz == 60) s.PhysicsHz = 360;
            s.FrameInterpolation = false;
        }
        if (legacy && version < 3) s.ClearSound = true; // before 3 the PS2's filter was the default, written out the same way
        if (!sawRygarWarning && s.Rygar) s.RygarWarningSeen = true; // existing users with Rygar Edition enabled skip the warning modal
        s.Resolution = $"{(int.TryParse(w, out var wi) ? Math.Max(320, wi) : 1920)}x{(int.TryParse(h, out var hi) ? Math.Max(240, hi) : 1080)}";
        return s;
    }

    public void Save(string? file = null)
    {
        file ??= Paths.SettingsFile;
        var parts = Resolution.Split('x');
        int w = parts.Length == 2 && int.TryParse(parts[0], out var pw) ? Math.Clamp(pw, 320, 16384) : 1920;
        int h = parts.Length == 2 && int.TryParse(parts[1], out var ph) ? Math.Clamp(ph, 240, 16384) : 1080;
        // The game cuts a line at '#': a disc path with one is passed on the command line only (Game.Launch).
        var disc = DiscFor(Disc.Trim(), file);
        if (disc.Contains('#') || disc.Any(char.IsControl)) disc = null;
        var values = new List<(string Key, string Value)>
        {
            ("settings_version", "4"),
            ("last_campaign", Campaigns.Last(LastCampaign) is null ? "" : LastCampaign),
            ("profile", Profile is "original" or "original_hd" ? Profile : "enhanced"),
            ("look_camera", B(LookCamera)),
            ("native_lines", B(NativeLines)),
            ("sharp_textures", B(SharpTextures)),
            ("rt_reflections", B(RtReflections)),
            ("rt_car_shadows", B(RtCarShadows)),
            ("msaa", Math.Clamp(Msaa, 0, 8).ToString(CultureInfo.InvariantCulture)),
            ("scene_lines", Math.Clamp(SceneLines, 1, 2).ToString(CultureInfo.InvariantCulture)),
            ("width", w.ToString(CultureInfo.InvariantCulture)),
            ("height", h.ToString(CultureInfo.InvariantCulture)),
            ("fullscreen", B(Fullscreen)),
            ("vsync", B(Vsync)),
            ("max_fps", Math.Clamp(MaxFps, 0, 1000).ToString(CultureInfo.InvariantCulture)),
            ("menu_fps", Options.MenuFpsOf(MenuFps.ToString(CultureInfo.InvariantCulture)).ToString(CultureInfo.InvariantCulture)),
            ("frame_interpolation", B(FrameInterpolation)),
            ("physics_hz", Options.PhysicsHzOf(PhysicsHz.ToString(CultureInfo.InvariantCulture)).ToString(CultureInfo.InvariantCulture)),
            ("aspect", Aspect is "16:9" or "4:3" ? Aspect : "native"),
            ("render_scale", RenderScale <= 0 ? "native" : Math.Clamp(RenderScale, 0.25, 8).ToString(CultureInfo.InvariantCulture)),
            ("clarity", B(Clarity)),
            ("old_renderer", B(OldRenderer)),
            ("legacy_specii", B(LegacySpecII)),
            ("launcher_music", Math.Clamp(LauncherMusic, 0, 100).ToString(CultureInfo.InvariantCulture)),
            ("launcher_sounds", Math.Clamp(LauncherSounds, 0, 100).ToString(CultureInfo.InvariantCulture)),
            ("launcher_window", LauncherWindow is "full" or "window" ? LauncherWindow : "auto"),
            ("launcher_setup", B(LauncherSetup)),
            ("launcher_interiors", B(WantInteriors)),
            ("launcher_car_photos", B(WantCarPhotos)),
            ("settings_reset", SettingsReset.ToString(CultureInfo.InvariantCulture)),
            ("launcher_notice", LauncherNotice == "reset" ? "reset" : ""),
            ("texture_packs", B(TexturePacks)),
            ("car_detail", Options.CarDetailOf(CarDetail)),
            ("ultrawide", B(Ultrawide)),
            ("deflicker", B(Deflicker)),
            ("perf_overlay", B(PerfOverlay)),
            ("tonemap", B(Tonemap)),
            ("trigger_effects", B(TriggerEffects)),
            ("controller_background", B(ControllerBackground)),
            ("showroom_rotate", B(ShowroomRotate)),
            ("stick_deadzone_left", StickDeadzoneLeft < 0 ? "auto" : N(Math.Clamp(StickDeadzoneLeft, 0, 50))),
            ("stick_deadzone_right", StickDeadzoneRight < 0 ? "auto" : N(Math.Clamp(StickDeadzoneRight, 0, 50))),
            ("sound_filter", ClearSound ? "clear" : "ps2"),
            ("sharp_ui", B(SharpUi)),
            ("ui_upscale", Options.UiUpscaleOf(UiUpscale)),
            // (the game cuts a line at '#')
            ("ui_font", UiFont.Contains('#') || UiFont.Any(char.IsControl) ? "" : UiFont.Trim()),
            ("gt3_camera", B(Gt3Camera)),
            ("chase_camera", B(ChaseCamera)),
            ("coop", B(Coop)),
            ("race_gauge", Options.RaceGaugeOf(RaceGauge)),
            ("grid_cars", Math.Clamp(GridCars, 6, Options.GridCarsMax).ToString(CultureInfo.InvariantCulture)),
            ("lap_multiplier", N(Math.Clamp(LapMultiplier, 1, Options.LapMultiplierMax))),
            ("start_type", Options.OneOf(Options.StartTypes, StartType)),
            ("ai_drivers", Options.OneOf(Options.AiDrivers, AiDrivers)),
            ("ai_strength", N(Math.Clamp(AiStrength, 80, 110))),
            ("skip_mission_wait", B(SkipMissionWait)),
            ("damage_driving", B(DamageDriving)),
            ("cockpit_mirrors", CockpitMirrors is "on" or "follow" ? CockpitMirrors : "off"),
            ("driving_aids", Options.OneOf(Options.DrivingAids, DrivingAids)),
            ("wheel", string.IsNullOrWhiteSpace(Wheel) || Wheel.Contains('#') || Wheel.Any(char.IsControl) ? "auto" : Wheel.Trim()),
            ("wheel_rotation", N(Math.Clamp(WheelRotation, 90, 2520))),
            ("wheel_deadzone", N(Math.Clamp(WheelDeadzone, 0, 20))),
            ("wheel_steer", Axis(WheelSteer) is { Length: > 0 } st ? st : "x"),
            ("wheel_throttle", Axis(WheelThrottle)),
            ("wheel_brake", Axis(WheelBrake)),
            ("wheel_clutch", Axis(WheelClutch)),
            ("ffb_gain", N(Math.Clamp(FfbGain, 0, 100))),
            ("ffb_spring", N(Math.Clamp(FfbSpring, 0, 200))),
            ("ffb_damper", N(Math.Clamp(FfbDamper, 0, 200))),
            ("ffb_constant", N(Math.Clamp(FfbConstant, 0, 200))),
            ("ffb_invert", B(FfbInvert)),
            ("vspec", B(Vspec)),
            ("random_prizes", B(RandomPrizes)),
            ("random_tracks", B(RandomTracks)),
            ("random_seed", Options.SeedOf(RandomSeed)),
            ("evo_off", EvoOffOf(EvoOff)),
            ("evo_on", EvoOffOf(EvoOn)),
            ("rygar", B(Rygar)),
            ("rygar_warning_seen", B(RygarWarningSeen)),
            ("rygar_off", EvoOffOf(RygarOff)),
            ("rygar_on", EvoOffOf(RygarOn)),
            ("use_specii_image", B(UseSpecIIImage)),
            ("soundtrack", Soundtrack == "europe" ? "europe" : "usa"),
            ("europe_disc", EuropeDisc.Contains('#') || EuropeDisc.Any(char.IsControl) ? "" : EuropeDisc),
            ("specii_sounds", B(SpecIISounds)),
            ("specii_event_changes", B(SpecIIEventChanges)),
            // the checked image, for the game (the game cuts a line at '#'; Spec II's own exe is not given it: SpecII.Launch)
            ("specii_image", UseSpecIIImage && SpecII.Disc is { } image && !image.Contains('#') && !image.Any(char.IsControl) ? image : ""),
            // triple and vr stay off in the file: the Triple screens and VR tabs' Play buttons turn them on for their runs
            ("triple", "false"),
            ("triple_resolution", RunResolution(TripleResolution)),
            ("triple_fullscreen", B(TripleFullscreen)),
            ("triple_mode", TripleMode == "physical" ? "physical" : "auto"),
            ("triple_fov", N(Math.Clamp(TripleFov, 0, 150))),
            ("triple_diag", N(Math.Clamp(TripleDiag, 10, 100))),
            ("triple_dist", N(Math.Clamp(TripleDist, 20, 300))),
            ("triple_bezel_mm", N(Math.Clamp(TripleBezelMm, 0, 100))),
            ("triple_gap_mm", N(Math.Clamp(TripleGapMm, 0, 300))),
            ("triple_angle_left", N(Math.Clamp(TripleAngleLeft, 0, 89))),
            ("triple_angle_right", N(Math.Clamp(TripleAngleRight, 0, 89))),
            ("triple_car_size", N(Math.Clamp(TripleCarSize, 0, 100))),
            ("telemetry", B(Telemetry)),
            ("discord_status", B(DiscordStatus)),
            ("telemetry_target", TelemetryTargetOf(TelemetryTarget) ?? "127.0.0.1:5300"),
            ("telemetry_format", TelemetryFormat == "horizon" ? "horizon" : "fm7"),
            ("vr", "off"),
            ("vr_mode", VrMode == "screen" ? "screen" : "stereo"),
            ("vr_resolution", RunResolution(VrResolution)),
            ("vr_screen_width", N(Math.Clamp(VrScreenWidth, 0.5, 10))),
            ("vr_screen_distance", N(Math.Clamp(VrScreenDistance, 0.5, 20))),
            ("vr_ipd", N(Math.Clamp(VrIpd, 0, 80))),
            ("vr_eye_scale", N(Math.Clamp(VrEyeScale, 0.5, 2))),
            ("vr_hud_distance", N(Math.Clamp(VrHudDistance, 0.3, 20))),
            ("vr_hud_size", N(Math.Clamp(VrHudSize, 15, 100))),
            ("memory_card", string.IsNullOrWhiteSpace(MemoryCard) || MemoryCard.Contains('#') || MemoryCard.Any(char.IsControl) ? Saves.Default : MemoryCard.Trim()),
        };
        if (!string.IsNullOrEmpty(disc)) values.Add(("disc", disc));
        // (no line while the save's own is kept: the game writes one)
        if (Options.LayoutOf(PadLayout) is { Length: > 0 } layout) values.Add(("pad_layout", layout));
        if (Options.ButtonsOf(PadButtons) is { Length: > 0 } buttons) values.Add(("pad_buttons", buttons));
        if (Options.ButtonsOf(WheelButtons) is { Length: > 0 } wheelButtons) values.Add(("wheel_buttons", wheelButtons));
        foreach (var (k, v) in RygarValues)
            if (ModuleValue("rygar_" + k, v)) values.Add(("rygar_" + k, v));

        var lines = File.Exists(file) ? File.ReadAllLines(file).ToList()
            : ["# Gran Turismo 4 (gt4pc) settings; the launcher edits this file.", ""];
        var written = new HashSet<string>();
        for (int i = 0; i < lines.Count; i++)
        {
            var key = KeyOf(lines[i]);
            if (key is null) continue;
            if (Retired.Contains(key)) { lines.RemoveAt(i--); continue; }
            int at = values.FindIndex(v => v.Key == key);
            if (at < 0 && key.StartsWith("rygar_")) { lines.RemoveAt(i--); continue; } // (an option back at its normal value)
            if (at < 0) continue;
            if (!written.Add(key)) { lines.RemoveAt(i--); continue; } // a key twice: the first one stays
            lines[i] = $"{key} = {values[at].Value}";
        }
        foreach (var (k, v) in values)
            if (!written.Contains(k)) lines.Add($"{k} = {v}");
        File.WriteAllText(file, string.Join("\n", lines).TrimEnd('\n') + "\n");
    }

    /// <summary>The disc line's path in full: one that isn't is from the settings file's folder (as src/host/settings.cpp has it).</summary>
    static string DiscFrom(string v, string file) => v.Length == 0 || Path.IsPathRooted(v) || (v.Length > 1 && v[1] == ':') ? v
        : Path.GetFullPath(v.Replace('\\', '/'), Path.GetDirectoryName(Path.GetFullPath(file))!);

    /// <summary>The disc line for an image: from the settings file's folder when it is in there, so the folder can be moved
    /// with the image in it (forward slashes: Windows and Linux both take them); in full anywhere else.</summary>
    static string DiscFor(string disc, string file)
    {
        if (!Path.IsPathFullyQualified(disc)) return disc;
        var from = Path.GetRelativePath(Path.GetDirectoryName(Path.GetFullPath(file))!, disc);
        return Path.IsPathRooted(from) || from == ".." || from.StartsWith(".." + Path.DirectorySeparatorChar) ? disc : from.Replace('\\', '/');
    }

    static string B(bool b) => b ? "true" : "false";
    /// <summary>evo_off as the game reads it: lowercase keys of letters, digits and _, comma-separated, each once.</summary>
    static string EvoOffOf(string? v) => string.Join(",", (v ?? "").Split(',').Select(k => k.Trim().ToLowerInvariant())
        .Where(k => k.Length is > 0 and <= 40 && k.All(c => c is (>= 'a' and <= 'z') or (>= '0' and <= '9') or '_')).Distinct());

    /// <summary>A built-in mod's option as the game reads it: a number or a word.</summary>
    static bool ModuleValue(string k, string v) => k.Length <= 40 && k is not ("rygar_off" or "rygar_on" or "rygar_warning_seen") && k.All(c => c is (>= 'a' and <= 'z') or (>= '0' and <= '9') or '_')
        && v.Length is > 0 and <= 20 && v.All(c => c is (>= 'a' and <= 'z') or (>= '0' and <= '9') or '.' or '_' or '-');

    /// <summary>A telemetry target as IPv4:port (a port alone: this PC), or null when it isn't one.</summary>
    static string? TelemetryTargetOf(string? v)
    {
        var p = (v ?? "").Trim().Split(':');
        var host = p.Length == 2 ? p[0].Trim() : "127.0.0.1";
        if (p.Length > 2 || !int.TryParse(p[^1], NumberStyles.None, CultureInfo.InvariantCulture, out var port) || port is < 1 or > 65535) return null;
        return host.Split('.').Length == 4 && System.Net.IPAddress.TryParse(host, out var ip) ? $"{ip}:{port}" : null;
    }

    /// <summary>A Triple screens or VR run's resolution: "same" (the Graphics tab's) or WIDTHxHEIGHT.</summary>
    public static string RunResolution(string v)
    {
        var p = (v ?? "").Trim().ToLowerInvariant().Split('x');
        return p.Length == 2 && int.TryParse(p[0], out var w) && int.TryParse(p[1], out var h) && w >= 320 && h >= 240 && w <= 16384 && h <= 16384
            ? $"{w}x{h}" : "same";
    }

    /// <summary>The window a run uses: the Graphics tab's, or the Triple screens or VR tab's own.</summary>
    public string ResolutionFor(string mode)
    {
        var own = mode == "triple" ? TripleResolution : mode == "vr" ? VrResolution : "same";
        return RunResolution(own) is var r && r != "same" ? r : Resolution;
    }

    // A line's key as the game reads it (before '#', before '=', trimmed, lower case), or null.
    static string? KeyOf(string raw)
    {
        var line = raw;
        int hash = line.IndexOf('#');
        if (hash >= 0) line = line[..hash];
        int eq = line.IndexOf('=');
        return eq <= 0 ? null : line[..eq].Trim().ToLowerInvariant();
    }

    static List<KeyValuePair<string, string>> Read(string file)
    {
        var list = new List<KeyValuePair<string, string>>();
        if (!File.Exists(file)) return list;
        foreach (var raw in File.ReadAllLines(file))
        {
            var key = KeyOf(raw);
            if (key is null) continue;
            var line = raw;
            int hash = line.IndexOf('#');
            if (hash >= 0) line = line[..hash];
            list.Add(new(key, line[(line.IndexOf('=') + 1)..].Trim()));
        }
        return list;
    }
}

/// <summary>Choices the Graphics page offers.</summary>
public static partial class Options
{
    public static readonly int[] Fps = [0, 60, 120, 144, 165, 240];
    /// <summary>The Triple screens tab's Simple field of view (triple_fov: each screen's vertical, degrees; 0 the camera's own).</summary>
    public static readonly (double Value, string Name)[] TripleFov =
        [(0, "Auto (the camera's own)"), (25, "25°"), (30, "30°"), (35, "35°"), (40, "40°"), (45, "45°"), (50, "50°"), (55, "55°"), (60, "60°")];
    public static readonly (string Value, string Name)[] VrModes =
        [("stereo", "Stereo: head-tracked 3D races"), ("screen", "Virtual screen: the game on a big screen")];

    /// <summary>The Triple screens tab's resolutions: three of each of the display's 16:9 modes side by side (an
    /// Eyefinity or Surround desktop), and the display's own modes already about three screens wide.</summary>
    public static List<string> TripleResolutions()
    {
        var list = new List<string>();
        foreach (var r in Resolutions())
        {
            var p = r.Split('x');
            int w = int.Parse(p[0]), h = int.Parse(p[1]);
            if (Math.Abs(w * 9 - h * 16) <= 16) list.Add($"{w * 3}x{h}");
            else if (w * 9 > h * 40) list.Add(r);
        }
        return list.Distinct().OrderBy(r => int.Parse(r.Split('x')[0])).ToList();
    }
    /// <summary>Race physics rates offered: the game steps the cars a whole number of times each 60 Hz frame.</summary>
    public static readonly int[] PhysicsHz = [60, 120, 180, 240, 360];
    public static readonly int[] MenuFps = [60, 120, 180, 240];
    /// <summary>Race grid sizes offered (Extended Grid): 6 is GT4's own.</summary>
    public const int GridCarsMax = 128;
    public static readonly int[] GridCars = [.. Enumerable.Range(6, 59), 72, 80, 88, 96, 104, 112, 120, GridCarsMax];
    /// <summary>Career lap multipliers offered (Extended Grid): 1 is GT4's own lap counts.</summary>
    public const double LapMultiplierMax = 10;
    public static readonly double[] LapMultipliers = [1, 1.25, 1.5, 2, 2.5, 3, 4, 5, LapMultiplierMax];
    /// <summary>How far away race cars keep their detailed models (car_detail).</summary>
    public static readonly (string Value, string Name)[] AiDrivers = [("auto", "Automatic"), ("modern", "Modern"), ("original", "Original")];
    public static readonly int[] AiStrengths = [80, 85, 90, 95, 100, 105, 110];
    public static readonly (string Value, string Name)[] StartTypes = [("original", "Original (by course)"), ("rolling", "Rolling"), ("standing", "Standing")];
    public static readonly (string Value, string Name)[] PadLayouts =
        [("modern", "Modern"), ("forza", "Forza"), ("shoulder", "Bumpers"), ("original", "Original")];
    public static string LayoutOf(string v) => v.Trim().ToLowerInvariant() is var l && (l is "custom" or "auto" || PadLayouts.Any(p => p.Value == l)) ? l : "";
    /// <summary>A list of "button:function" as gt4.ini takes it; anything else in it is left out.</summary>
    public static string ButtonsOf(string v) => v.Trim() == "original" ? "original"
        : string.Join(' ', v.Split(' ', StringSplitOptions.RemoveEmptyEntries).Where(w => System.Text.RegularExpressions.Regex.IsMatch(w, "^[a-z0-9_]+:[a-z0-9_,-]+$")));
    public static readonly (string Value, string Name)[] DrivingAids = [("original", "Each car's own"), ("tcs", "TCS only"), ("off", "Off")];
    /// <summary>A randomizer seed as gt4.ini can hold it: no '#' (the game cuts a line there) and at most 32 characters.</summary>
    public static string SeedOf(string? v)
    {
        var s = string.Concat((v ?? "").Where(c => c != '#' && !char.IsControl(c))).Trim();
        return s.Length > 32 ? s[..32].Trim() : s;
    }
    /// <summary>The choice v names, or the first (GT4's own).</summary>
    public static string OneOf((string Value, string Name)[] choices, string v) =>
        choices.Select(c => c.Value).FirstOrDefault(c => c == v.Trim().ToLowerInvariant()) ?? choices[0].Value;
    public static readonly (string Value, string Name)[] CarDetails = [("original", "Original (PS2)"), ("high", "High"), ("ultra", "Ultra"), ("max", "Max"), ("auto", "Auto")];
    public static string CarDetailOf(string v) =>
        CarDetails.Select(d => d.Value).FirstOrDefault(d => d == v.Trim().ToLowerInvariant()) ?? "high";
    /// <summary>The chase view's gauges (race_gauge); each has a preview, wwwroot/gauge_(value).jpg.</summary>
    public static readonly (string Value, string Name, string About)[] RaceGauges =
        [("original", "Original", "GT4's own digital readout"), ("arc", "Open arc", "GT4's blue blocks, bent round the gear"),
         ("sweep", "Sweep", "A 90s digital dash: a bar, no needle"), ("heritage", "Heritage", "A painted clock with a drum counter"),
         ("ring", "Gear ring", "The gear with a thin rev line round it")];
    public static string RaceGaugeOf(string v) =>
        v.Trim().ToLowerInvariant() == "console" ? "arc" : // (up to 0.9.11, the one it replaced)
        RaceGauges.Select(g => g.Value).FirstOrDefault(g => g == v.Trim().ToLowerInvariant()) ?? "original";
    /// <summary>As the game reads render_scale: native, auto, 0 or below (or anything else it can't read) is 0, native.</summary>
    public static double RenderScaleOf(string v) =>
        double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out var r) && r > 0 ? Math.Clamp(r, 0.25, 8) : 0;
    /// <summary>As the game reads physics_hz: the nearest multiple of 60, 60 to 960.</summary>
    public static int PhysicsHzOf(string v) =>
        int.TryParse(v, NumberStyles.Integer, CultureInfo.InvariantCulture, out var hz) ? Math.Clamp((hz + 30) / 60, 1, 16) * 60 : 60;
    /// <summary>As the game reads menu_fps: the nearest of 60, 120, 180 and 240 (nothing it can read: 60).</summary>
    public static int MenuFpsOf(string v) =>
        int.TryParse(v, NumberStyles.Integer, CultureInfo.InvariantCulture, out var fps) ? Math.Clamp((Math.Clamp(fps, 0, 1000) + 30) / 60, 1, 4) * 60 : 60;
    public static readonly (string Value, string Name)[] Aspects =
        [("native", "Fill the screen (widescreen)"), ("16:9", "16:9"), ("4:3", "4:3 (as on the PS2)")];
    // render_scale: native (0), the window's own resolution, or the PS2's 640x448 picture times this, per axis.
    public static readonly (double Value, string Name)[] RenderScale =
        [(0, "Native (your screen's resolution)"), (1, "1x (PS2, 640 × 448)"), (2, "2x (1280 × 896)"), (3, "3x (1920 × 1344)"), (4, "4x (2560 × 1792)"), (5, "5x (3200 × 2240)"), (6, "6x (3840 × 2688)")];

    // ui_upscale: the display the menus' and HUD's art is redrawn for (3x and 4x the PS2's), and the internal
    // resolution that suits it
    public static readonly (string Value, string Name, double Scale)[] UiUpscale =
        [("off", "Off", 1), ("1080p", "1080p", 3), ("1440p", "1440p", 4)];

    /// <summary>A ui_upscale value as the launcher shows it (the game also takes 2-4: those map to the nearest).</summary>
    public static string UiUpscaleOf(string v) => v.Trim().ToLowerInvariant() switch
    {
        "1080p" or "1080" or "2" or "3" => "1080p",
        "1440p" or "1440" or "4" => "1440p",
        _ => "off",
    };

    // ui_font: the font families installed on this PC (Windows' font registrations, per machine and per user),
    // their style words dropped ("Segoe UI Bold (TrueType)" is Segoe UI)
    static readonly Lazy<string[]> fonts = new(() =>
    {
        var styles = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
        {
            "regular", "bold", "italic", "oblique", "light", "semilight", "semibold", "demibold", "demi", "black", "heavy", "medium",
            "thin", "extralight", "ultralight", "extrabold", "ultrabold", "condensed", "semicondensed", "narrow", "book", "roman",
        };
        var names = new SortedSet<string>(StringComparer.OrdinalIgnoreCase);
        // Linux: the families fontconfig knows (Wine shows the game the same fonts)
        if (!OperatingSystem.IsWindows())
        {
            try
            {
                foreach (var line in Platform.Said("fc-list", ": family").Split('\n'))
                    if (line.Split(',')[0].Trim() is { Length: > 0 } family && !family.StartsWith('.')) names.Add(family);
            }
            catch { }
            return names.ToArray();
        }
        foreach (var root in new[] { Microsoft.Win32.Registry.LocalMachine, Microsoft.Win32.Registry.CurrentUser })
        {
            using var k = root.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Fonts");
            if (k is null) continue;
            foreach (var value in k.GetValueNames())
            {
                int paren = value.IndexOf(" (", StringComparison.Ordinal);
                if (paren < 0 || !value.EndsWith("Type)", StringComparison.Ordinal)) continue; // TrueType and OpenType only
                foreach (var face in value[..paren].Split(" & "))
                {
                    var words = face.Trim().Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();
                    while (words.Count > 1 && styles.Contains(words[^1])) words.RemoveAt(words.Count - 1);
                    if (words.Count > 0 && !words[0].StartsWith('@')) names.Add(string.Join(' ', words));
                }
            }
        }
        return names.ToArray();
    });
    public static string[] InstalledFonts() => fonts.Value;
    /// <summary>The font that comes with the port (assets/fonts, in fonts beside gt4pc.exe): the default ui_font.</summary>
    public const string BundledFont = "TeX Gyre Adventor";

    /// <summary>A wheel axis as gt4.ini takes it: x y z rx ry rz s0 s1, '+' or '-' in front for the way pressed.</summary>
    public static readonly HashSet<string> WheelAxes = new[] { "x", "y", "z", "rx", "ry", "rz", "s0", "s1" }
        .SelectMany(a => new[] { a, "+" + a, "-" + a }).ToHashSet();

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct DEVMODE
    {
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
        public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
        public int dmFields, dmPositionX, dmPositionY, dmDisplayOrientation, dmDisplayFixedOutput;
        public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
        public short dmLogPixels;
        public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
        public int dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth, dmPanningHeight;
    }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    static extern bool EnumDisplaySettingsW(string? device, int mode, ref DEVMODE dm);

    /// <summary>The primary display's modes from 1280x720 up, smallest first (as the PGR4 launcher lists them).</summary>
    public static List<string> Resolutions()
    {
        var set = new HashSet<(int, int)>();
        if (Platform.Mac)
            foreach (var (w, h) in MacModes())
            {
                if (w >= 1280 && h >= 720) set.Add((w, h));
            }
        else if (Platform.Linux)
            foreach (var (w, h) in LinuxModes())
            {
                if (w >= 1280 && h >= 720) set.Add((w, h));
            }
        else
        {
            var dm = new DEVMODE { dmSize = (short)Marshal.SizeOf<DEVMODE>() };
            for (int i = 0; EnumDisplaySettingsW(null, i, ref dm); i++)
                if (dm.dmPelsWidth >= 1280 && dm.dmPelsHeight >= 720) set.Add((dm.dmPelsWidth, dm.dmPelsHeight));
        }
        if (set.Count == 0) set.Add((1280, 720));
        return set.OrderBy(m => (long)m.Item1 * m.Item2).Select(m => $"{m.Item1}x{m.Item2}").ToList();
    }
}

public static partial class Options
{
    // Linux: the connected outputs' modes from xrandr (X11 and XWayland list them alike); without it, the common
    // 16:9 sizes. Wine offers the game the same modes. (As the FM2 launcher.)
    static IEnumerable<(int, int)> LinuxModes()
    {
        var modes = new List<(int, int)>();
        try
        {
            foreach (var line in Platform.Said("xrandr", "--query").Split('\n'))
            {
                var m = System.Text.RegularExpressions.Regex.Match(line, @"^\s+(\d+)x(\d+)\s");
                if (m.Success) modes.Add((int.Parse(m.Groups[1].Value), int.Parse(m.Groups[2].Value)));
            }
        }
        catch { }
        return modes.Count > 0 ? modes : [(1280, 720), (1600, 900), (1920, 1080), (2560, 1440), (3840, 2160)];
    }

    // macOS: the common 16:9 and 16:10 sizes up to the main display's own (system_profiler's "Resolution: W x H",
    // in real pixels), and that size itself. The game's window is sized in these pixels too.
    static IEnumerable<(int, int)> MacModes()
    {
        int maxW = 3840, maxH = 2400;
        var own = new List<(int, int)>();
        try
        {
            var psi = new ProcessStartInfo("system_profiler", "SPDisplaysDataType") { RedirectStandardOutput = true, UseShellExecute = false };
            using var p = Process.Start(psi)!;
            var text = p.StandardOutput.ReadToEnd();
            p.WaitForExit(5000);
            foreach (System.Text.RegularExpressions.Match m in System.Text.RegularExpressions.Regex.Matches(text, @"Resolution:\s*(\d+)\s*x\s*(\d+)"))
                own.Add((int.Parse(m.Groups[1].Value), int.Parse(m.Groups[2].Value)));
            if (own.Count > 0) (maxW, maxH) = own[0];
        }
        catch { }
        (int, int)[] common = [(1280, 720), (1280, 800), (1440, 900), (1600, 900), (1680, 1050), (1920, 1080), (1920, 1200), (2560, 1440), (2560, 1600), (2880, 1800), (3024, 1964), (3456, 2234), (3840, 2160)];
        return common.Where(m => m.Item1 <= maxW && m.Item2 <= maxH).Concat(own);
    }
}

/// <summary>The Wheel page's questions to the game: gt4pc.exe --wheel-probe lists the wheels DirectInput sees and, given
/// a time, which axis moved furthest in it (a pedal being pressed). Its log goes to a temporary folder so the player's
/// gt4.log stays as it was.</summary>
public static class Wheels
{
    /// <summary>One gentle push to the left on a wheel with force feedback (the setup's: which way did it go?).</summary>
    public static async Task Pull(string device)
    {
        if (!File.Exists(Paths.Exe)) throw new InvalidOperationException("gt4pc.exe is missing from this install.");
        var dir = Path.Combine(Path.GetTempPath(), "gt4pc-wheel");
        Directory.CreateDirectory(dir);
        using var p = Process.Start(Game.Command(Paths.Exe, ["--wheel-pull", device], new() { ["GT4_LOG_DIR"] = Platform.WinePath(dir) })) ?? throw new InvalidOperationException("gt4pc.exe didn't start.");
        using var cts = new CancellationTokenSource(TimeSpan.FromSeconds(20));
        try { await p.WaitForExitAsync(cts.Token); }
        catch (OperationCanceledException)
        {
            try { p.Kill(true); } catch { }
            Game.EndStray("--wheel-pull");
            throw new InvalidOperationException("The wheel didn't answer.");
        }
        if (p.ExitCode != 0) throw new InvalidOperationException(p.ExitCode == 2 ? "This wheel has no force feedback." : "The wheel didn't take the force. Another program may be using it.");
    }

    public static async Task<JsonNode?> Probe(double seconds)
    {
        if (!File.Exists(Paths.Exe)) throw new InvalidOperationException($"{Paths.ExeName} is missing from this install.");
        var dir = Path.Combine(Path.GetTempPath(), "gt4pc-wheel");
        Directory.CreateDirectory(dir);
        var file = Path.Combine(dir, "wheels.json");
        File.Delete(file);
        var psi = Game.Command(Paths.Exe, ["--wheel-probe", Platform.WinePath(file), seconds.ToString(CultureInfo.InvariantCulture)],
            new() { ["GT4_LOG_DIR"] = Platform.WinePath(dir) });
        using var p = Process.Start(psi) ?? throw new InvalidOperationException($"{Paths.ExeName} didn't start.");
        using var cts = new CancellationTokenSource(TimeSpan.FromSeconds(seconds + 15));
        try { await p.WaitForExitAsync(cts.Token); }
        catch (OperationCanceledException)
        {
            // a probe that never ends (0.2.0's hung on exit, after writing its answer) would leave the launcher
            // thinking the game runs: end it and its game process
            try { p.Kill(entireProcessTree: true); } catch { }
            Game.EndStray("--wheel-probe");
        }
        try { return File.Exists(file) ? JsonNode.Parse(await File.ReadAllTextAsync(file)) : null; }
        catch (IOException) { return null; }
    }
}

/// <summary>Starting the game: gt4pc.exe --boot "disc image", in its own folder (gt4.ini, gt4.log and the memory card
/// are beside it).</summary>
public static class Game
{
    /// <summary>The retail game or Spec II (SpecII.cs) runs from this install: one at a time, and no update meanwhile.</summary>
    public static bool Running => RunningIn(Paths.GameDir, SpecII.Dir) is not null;

    /// <summary>No second game: says so, and in launcher.log which process it is (a player may see none).</summary>
    public static void OnlyOne()
    {
        if (RunningIn(Paths.GameDir, SpecII.Dir) is not { } what) return;
        LauncherLog.Note($"launch: not started, a game is running already: {what}");
        throw new InvalidOperationException("The game is already running.");
    }

    /// <summary>A Windows program or DLL built for x64 (its PE header's machine), not x86.</summary>
    public static bool Is64(string file)
    {
        try
        {
            using var f = File.OpenRead(file);
            var b = new byte[0x40];
            if (f.Read(b, 0, b.Length) != b.Length || b[0] != 'M' || b[1] != 'Z') return false;
            f.Position = BitConverter.ToInt32(b, 0x3C) + 4;
            var m = new byte[2];
            return f.Read(m, 0, 2) == 2 && BitConverter.ToUInt16(m, 0) == 0x8664;
        }
        catch { return false; }
    }

    /// <summary>The VR tab works: the 64-bit OpenXR loader is beside gt4pc.exe (src/host/xr.cpp).</summary>
    public static bool VrBuilt => !Platform.Linux && Is64(Path.Combine(Paths.GameDir, "openxr_loader.dll")); // (Linux: no OpenXR runtime under Wine)

    /// <summary>A game runs from one of these folders (Misplaced.cs).</summary>
    public static bool RunningAt(params string[] dirs) => RunningIn(dirs) is not null;

    // The game that runs from one of these folders, in a few words; null: none.
    static string? RunningIn(params string[] dirs)
    {
        if (Platform.Linux) return WineGames().Where(g => !g.Helper && dirs.Any(d => SameDir(g.Dir, d))).Select(g => $"pid {g.Pid}").FirstOrDefault();
        string? found = null;
        foreach (var p in Process.GetProcesses())
            using (p)
                if (found is null && IsPort(p)
                    && p.Id != WheelWatch.Pid // the wheel's live inputs, not a game
                    && IsGame(p, dirs) is { } why)
                    found = $"{p.ProcessName}, pid {p.Id}{why}";
        return found;
    }

    static bool IsPort(Process p)
    {
        try { return p.ProcessName.StartsWith("gt4pc", StringComparison.OrdinalIgnoreCase); } catch { return false; } // (gone)
    }

    static string? IsGame(Process p, string[] dirs)
    {
        if (HasEnded(p.Id)) { Ending(p); return null; } // (a moment for it to let go of its files)
        var (files, line) = Look(p);
        if (files.Count > 0 && !files.Any(f => dirs.Any(d => SameDir(Path.GetDirectoryName(f) ?? "", d)))) return null;
        if (line.Length > 0 && IsHelper(line)) return null;
        // nothing to be read: it is ending, or not ours to look into. Then it is taken for the game
        return files.Count > 0 && line.Length > 0 ? "" : Ending(p) ? null : ", which can't be looked into";
    }

    /// <summary>Windows and the Mac: the exe a process runs, by each name it is known by (none: can't be read), and its command
    /// line. MainModule asks the process itself, by its list of modules, and one that was started suspended and never went
    /// on has none: the game's second process (src/hal/memory.cpp), if the first is ended meanwhile. It was taken for the
    /// player's game, and stayed until Windows was restarted. Windows knows its file, and its command line is there.</summary>
    static (List<string> Files, string Line) Look(Process p)
    {
        var files = new List<string>();
        var line = CommandLine(p);
        try { if (p.MainModule?.FileName is { Length: > 0 } file) files.Add(file); } catch { }
        if (files.Count > 0 || Platform.Mac) return (files, line);
        // (the second is the path it was started by, as MainModule's: Windows' own has a linked folder's real place)
        if (ImageFile(p.Id) is { } image) files.Add(image);
        if (files.Count > 0 && line.StartsWith('"') && line.IndexOf('"', 1) is > 1 and var end) files.Add(line[1..end]);
        return (files, line);
    }

    // A process can't be looked into while it ends either: the garage's own run closing was taken for the player's game.
    static bool Ending(Process p)
    {
        try { return p.WaitForExit(1000) || HasEnded(p.Id); } catch { return HasEnded(p.Id); }
    }

    static T? Ask<T>(int pid, Func<IntPtr, T?> ask)
    {
        if (!OperatingSystem.IsWindows()) return default;
        var h = OpenProcess(0x1000 /* PROCESS_QUERY_LIMITED_INFORMATION: a game run as administrator gives this too */, false, pid);
        if (h == IntPtr.Zero) return default;
        try { return ask(h); } finally { CloseHandle(h); }
    }

    static string? ImageFile(int pid) => Ask(pid, h =>
    {
        var name = new char[32768];
        int n = name.Length;
        return QueryFullProcessImageNameW(h, 0, name, ref n) && n > 0 ? new string(name, 0, n) : null;
    });

    /// <summary>Windows: this process was ended, whether or not it is gone (PROCESS_EXTENDED_BASIC_INFORMATION's IsProcessDeleting):
    /// one with a thread still inside a graphics driver that hangs stays, and is no game any more.</summary>
    static bool HasEnded(int pid) => Ask(pid, h =>
    {
        int size = IntPtr.Size * 8, flags = IntPtr.Size * 7; // its own size, PROCESS_BASIC_INFORMATION, the flags
        var info = Marshal.AllocHGlobal(size);
        try
        {
            for (int i = 0; i < size; i++) Marshal.WriteByte(info, i, 0);
            Marshal.WriteIntPtr(info, size);
            return NtQueryInformationProcess(h, 0 /* ProcessBasicInformation */, info, size, out _) == 0 && (Marshal.ReadInt32(info, flags) & 4) != 0;
        }
        finally { Marshal.FreeHGlobal(info); }
    });

    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool QueryFullProcessImageNameW(IntPtr process, uint flags, char[] name, ref int size);

    static bool SameDir(string a, string b) =>
        string.Equals(Path.TrimEndingDirectorySeparator(a), Path.TrimEndingDirectorySeparator(b), StringComparison.OrdinalIgnoreCase);

    // The helper runs the launcher starts (the wheel's inputs, the mods' disc lists, the garage's picture, the campaign
    // editor): not a game.
    static readonly string[] HelperArgs = ["--wheel-watch", "--wheel-probe", "--wheel-pull", "--list-files", "--get-files", Campaigns.HelperArg, Garage.Mark];

    /// <summary>Linux: the port's processes under Wine or Proton. Each is a wine process whose command line starts with
    /// the exe (a Z:\ or unix path); the 64-bit game is two of them (it starts itself again with the PS2's memory).</summary>
    static IEnumerable<(int Pid, string Dir, bool Helper, string[] Args)> WineGames()
    {
        IEnumerable<string> dirs;
        try { dirs = Directory.EnumerateDirectories("/proc"); } catch { yield break; }
        foreach (var dir in dirs)
        {
            if (!int.TryParse(Path.GetFileName(dir), out var pid) || pid == Environment.ProcessId) continue;
            string[] args;
            try { args = File.ReadAllText(Path.Combine(dir, "cmdline")).Split('\0', StringSplitOptions.RemoveEmptyEntries); } catch { continue; }
            if (args.Length == 0) continue;
            var exe = Platform.HostPath(args[0]).Replace('\\', '/');
            var name = exe[(exe.LastIndexOf('/') + 1)..];
            if (!name.StartsWith("gt4pc", StringComparison.OrdinalIgnoreCase) || !name.EndsWith(".exe", StringComparison.OrdinalIgnoreCase)) continue;
            yield return (pid, exe.Contains('/') ? exe[..exe.LastIndexOf('/')] : "", args.Any(a => HelperArgs.Contains(a)), args);
        }
    }

    static bool IsHelper(string commandLine) => HelperArgs.Any(a => commandLine.Contains(" " + a, StringComparison.Ordinal));

    /// <summary>Ends every helper run of this install. The helpers are hidden games: one that outlived its launcher (its
    /// window closed while the garage's picture was taken) ran on unseen, and the next launcher took it for the player's
    /// game and would not update. Called when the launcher starts (the only one: Program.cs) and when it closes.</summary>
    public static void EndHelpers(string? of = null)
    {
        var folder = of ?? Paths.GameDir;
        if (Platform.Linux)
        {
            foreach (var g in WineGames().Where(g => g.Helper && SameDir(g.Dir, folder)).ToList())
                try { using var p = Process.GetProcessById(g.Pid); p.Kill(); } catch { }
            return;
        }
        // a helper is two processes, and the first may start the second just as they are looked for: until there are none
        var done = new HashSet<int>();
        for (int before = -1; done.Count > before;)
        {
            before = done.Count;
            foreach (var p in Process.GetProcesses())
                using (p)
                    try
                    {
                        if (!IsPort(p) || done.Contains(p.Id) || HasEnded(p.Id)) continue;
                        var (files, line) = Look(p);
                        if (!IsHelper(line) || !files.Any(f => SameDir(Path.GetDirectoryName(f) ?? "", folder))) continue;
                        p.Kill();
                        done.Add(p.Id);
                        LauncherLog.Note("ended a helper left running: " + HelperArgs.First(a => line.Contains(" " + a, StringComparison.Ordinal)));
                        p.WaitForExit(1000);
                    }
                    catch { } // gone already, or not ours to look into
        }
    }

    /// <summary>Windows and the Mac: a process's command line ("" when it can't be read).</summary>
    static string CommandLine(Process p)
    {
        if (Platform.Mac)
            try
            {
                var ask = new ProcessStartInfo("/bin/ps", ["-ww", "-o", "command=", "-p", p.Id.ToString(CultureInfo.InvariantCulture)]) { RedirectStandardOutput = true };
                using var ps = Process.Start(ask)!;
                return ps.StandardOutput.ReadToEnd();
            }
            catch { return ""; }
        return Ask(p.Id, h =>
        {
            var buffer = Marshal.AllocHGlobal(0x10010); // a UNICODE_STRING and the longest text one holds
            try
            {
                if (NtQueryInformationProcess(h, 60 /* ProcessCommandLineInformation */, buffer, 0x10010, out _) != 0) return "";
                return Marshal.PtrToStringUni(Marshal.ReadIntPtr(buffer, IntPtr.Size), (ushort)Marshal.ReadInt16(buffer) / 2);
            }
            finally { Marshal.FreeHGlobal(buffer); }
        }) ?? "";
    }
    [DllImport("ntdll.dll")]
    static extern int NtQueryInformationProcess(IntPtr process, int what, IntPtr buffer, int size, out int needed);

    /// <summary>Linux: ends the wine processes left by a helper run that was stopped (killing the proton or wine
    /// process does not always take the Windows program with it).</summary>
    public static void EndStray(string arg)
    {
        if (!Platform.Linux) return;
        foreach (var g in WineGames().Where(g => g.Args.Contains(arg)).ToList())
            try { using var p = Process.GetProcessById(g.Pid); p.Kill(); } catch { }
    }

    /// <summary>Linux: Proton as play.sh finds it: $PROTON, else Proton Experimental, 11, 10 or 9 in any of Steam's
    /// libraries (libraryfolders.vdf: another drive, a Steam Deck's card), else the newest GE-Proton in compatibilitytools.d.</summary>
    public static string? Proton()
    {
        if (Environment.GetEnvironmentVariable("PROTON") is { Length: > 0 } set) return File.Exists(set) ? set : null;
        var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        var steams = new[] { ".local/share/Steam", ".steam/steam", ".steam/root", ".var/app/com.valvesoftware.Steam/data/Steam" }.Select(s => Path.Combine(home, s)).ToList();
        var libraries = new List<string>(steams);
        foreach (var steam in steams)
            try
            {
                var vdf = Path.Combine(steam, "steamapps", "libraryfolders.vdf");
                if (File.Exists(vdf))
                    foreach (System.Text.RegularExpressions.Match m in System.Text.RegularExpressions.Regex.Matches(File.ReadAllText(vdf), "\"path\"\\s+\"([^\"]+)\""))
                        libraries.Add(m.Groups[1].Value.Replace("\\\\", "\\"));
            }
            catch { }
        foreach (var name in new[] { "Proton - Experimental", "Proton 11.0", "Proton 10.0", "Proton 9.0" })
            foreach (var lib in libraries)
            {
                var proton = Path.Combine(lib, "steamapps", "common", name, "proton");
                if (File.Exists(proton)) return proton;
            }
        foreach (var steam in steams)
            try
            {
                var tools = Path.Combine(steam, "compatibilitytools.d");
                if (Directory.Exists(tools))
                    foreach (var dir in Directory.GetDirectories(tools, "GE-Proton*").OrderByDescending(d => d, StringComparer.OrdinalIgnoreCase))
                        if (File.Exists(Path.Combine(dir, "proton"))) return Path.Combine(dir, "proton");
            }
            catch { }
        return null;
    }

    /// <summary>Linux without Proton: wine itself ($GT4_WINE, else wine on the PATH), in its own prefix ($WINEPREFIX).</summary>
    public static string? Wine()
    {
        if (Environment.GetEnvironmentVariable("GT4_WINE") is { Length: > 0 } set) return File.Exists(set) ? set : null;
        foreach (var dir in (Environment.GetEnvironmentVariable("PATH") ?? "").Split(':', StringSplitOptions.RemoveEmptyEntries))
            if (File.Exists(Path.Combine(dir, "wine"))) return Path.Combine(dir, "wine");
        return null;
    }

    /// <summary>What runs the Windows game here: "proton", "wine", or null (Windows itself; on Linux, none found).</summary>
    public static string? Runner => !Platform.Linux ? null : Proton() is not null ? "proton" : Wine() is not null ? "wine" : null;

    /// <summary>
    /// A run of one of the port's exes with these arguments and variables: the exe itself on Windows; on Linux through
    /// Proton ("proton run", the prefix in Paths.CompatData) or else Wine, with Microsoft's shader compiler beside the
    /// exe preferred (Wine's own can't compile the renderer's shaders). File paths among the arguments must already be
    /// in the game's form (Platform.WinePath). <paramref name="output"/>: where Proton's or Wine's own output goes
    /// (null: to standard output, for a caller that reads it). <paramref name="input"/>: the program reads our pipe.
    /// </summary>
    public static ProcessStartInfo Command(string exe, IEnumerable<string> args, Dictionary<string, string>? env = null, string? output = "/dev/null", bool input = false)
    {
        ProcessStartInfo psi;
        if (!Platform.Linux)
        {
            psi = new ProcessStartInfo(exe);
            foreach (var a in args) psi.ArgumentList.Add(a);
        }
        else
        {
            var proton = Proton();
            var wine = proton is null ? Wine() : null;
            if (proton is null && wine is null)
                throw new InvalidOperationException("No Proton or Wine found: install Proton Experimental in Steam (Library, search \"Proton Experimental\"), or set PROTON to its proton script.");
            // exec "proton" run "exe" args... (or "wine" "exe" args...), Proton's own lines to a file of their own
            psi = new ProcessStartInfo("sh");
            psi.ArgumentList.Add("-c");
            psi.ArgumentList.Add(input ? "exec \"$@\"" // (a helper spoken to: its pipes are the caller's)
                : output is null ? "exec \"$@\" 2>/dev/null </dev/null" : "out=$1; shift; exec \"$@\" >\"$out\" 2>&1 </dev/null");
            psi.ArgumentList.Add("sh");
            if (output is not null && !input) psi.ArgumentList.Add(output);
            if (proton is not null) { psi.ArgumentList.Add(proton); psi.ArgumentList.Add("run"); }
            else psi.ArgumentList.Add(wine!);
            psi.ArgumentList.Add(exe);
            foreach (var a in args) psi.ArgumentList.Add(a);
            if (proton is not null)
            {
                Directory.CreateDirectory(Paths.CompatData);
                var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
                psi.Environment["STEAM_COMPAT_CLIENT_INSTALL_PATH"] = Environment.GetEnvironmentVariable("STEAM_COMPAT_CLIENT_INSTALL_PATH") is { Length: > 0 } s ? s : Path.Combine(home, ".steam", "steam");
                psi.Environment["STEAM_COMPAT_DATA_PATH"] = Paths.CompatData;
            }
            if (File.Exists(Path.Combine(Path.GetDirectoryName(exe)!, "d3dcompiler_47.dll")))
            {
                var overrides = Environment.GetEnvironmentVariable("WINEDLLOVERRIDES");
                psi.Environment["WINEDLLOVERRIDES"] = "d3dcompiler_47=n" + (string.IsNullOrEmpty(overrides) ? "" : ";" + overrides);
            }
        }
        psi.WorkingDirectory = Path.GetDirectoryName(exe)!;
        psi.UseShellExecute = false;
        psi.CreateNoWindow = true; // (an older gt4pc.exe is a console program)
        foreach (var (k, v) in env ?? []) psi.Environment[k] = v;
        return psi;
    }

    /// <summary>A PS2 DVD image: an ISO 9660 volume (CD001 at sector 16) of at least 1 GB.</summary>
    /// <summary>A CHD image (MAME's compressed hunks of data): "MComprHD" at its start.</summary>
    public static bool IsChd(Stream f)
    {
        var magic = new byte[8];
        f.Position = 0;
        return f.Read(magic, 0, 8) == 8 && Encoding.ASCII.GetString(magic) == "MComprHD";
    }

    public static bool IsDiscImage(string path)
    {
        try
        {
            if (string.IsNullOrWhiteSpace(path) || !File.Exists(path)) return false;
            using var f = File.OpenRead(path);
            if (IsChd(f)) return f.Length >= (256L << 20); // MAME's compressed image (chdman createdvd); gt4pc reads it
            if (f.Length < (1L << 30)) return false;
            var id = new byte[5];
            f.Position = 16 * 2048 + 1;
            f.ReadExactly(id);
            return Encoding.ASCII.GetString(id) == "CD001";
        }
        catch { return false; }
    }

    /// <summary>
    /// Starts the game. A start that fails, or a game that closes within a few seconds, comes back as an error the
    /// page shows, and every launch is noted in launcher.log (sent with reports): a player whose game never opened
    /// its own gt4.log (#10 in the reports: "Click play and nothing happens. No log") left nothing to go on.
    /// </summary>
    public static async Task Launch(string mode = "normal")
    {
        await Garage.Stop();
        Campaigns.Stop();
        if (!File.Exists(Paths.Exe)) throw new InvalidOperationException(Platform.Mac
            ? "The game isn't beside the launcher. Keep GT4 ReGPU inside the GT4-ReGPU-Mac folder, with gt4pc and the rest."
            : $"gt4pc.exe isn't at {Paths.Exe}. If your antivirus quarantined it, restore it and allow it.");
        OnlyOne();
        var disc = GameSettings.Load().Disc;
        if (!File.Exists(disc)) throw new InvalidOperationException("Pick your Gran Turismo 4 disc image first (Options, Disc).");
        // the last career, when it is a campaign's: which one, and its saved game
        var env = Campaigns.PlayEnvironment();
        // mode: the garage's normal run, or a Triple screens or VR run (that mode and its window for this run only)
        if (mode is "triple" or "vr")
        {
            var s = GameSettings.Load();
            if (mode == "triple") { env["GT4_TRIPLE"] = "1"; env["GT4_FULLSCREEN"] = s.TripleFullscreen ? "1" : "0"; }
            else env["GT4_VR"] = s.VrMode == "screen" ? "screen" : "stereo";
            env["GT4_RESOLUTION"] = s.ResolutionFor(mode);
            LauncherLog.Note($"launch: {mode} run, {env["GT4_RESOLUTION"]}");
        }
        await Start(Paths.Exe, disc, Paths.Log, env: env, fallback: true);
    }

    /// <summary>Starts an exe of the port with --boot disc, in its own folder (its gt4.ini, gt4.log and memory card
    /// are beside it): gt4pc.exe, or Spec II's gt4pc-specii.exe (SpecII.Launch).</summary>
    public static async Task Start(string exe, string disc, string log, string game = "The game", Dictionary<string, string>? env = null, bool fallback = false, Action<Process>? running = null)
    {
        var name = Path.GetFileName(exe);
        // (Linux: without Microsoft's shader compiler the game starts and draws wrong: ShaderCompiler)
        if (Platform.Linux && ShaderCompiler.Problem(exe) is { } compiler)
        {
            LauncherLog.Note($"launch: {exe} not started: {compiler}");
            throw new InvalidOperationException(compiler);
        }
        var runnerLog = Path.Combine(Path.GetDirectoryName(exe)!, "proton.log");
        var psi = Command(exe, ["--boot", Platform.WinePath(disc)], env, runnerLog);
        LauncherLog.Note($"launch: {exe} --boot \"{disc}\" (game {Updater.InstalledVersion()}, launcher {Updater.LauncherVersion} in {AppContext.BaseDirectory}{(Platform.Linux ? ", through " + (Proton() ?? Wine()) : "")})");
        var started = DateTime.Now;
        Process? p;
        try { p = Process.Start(psi); }
        catch (Exception ex) when (Platform.Linux && ex is not InvalidOperationException)
        {
            LauncherLog.Note($"launch: failed to start: {ex.GetType().Name}: {ex.Message}");
            throw new InvalidOperationException($"{name} didn't start: {ex.Message}");
        }
        catch (Exception ex) when (!Platform.Linux)
        {
            LauncherLog.Note($"launch: failed to start: {ex.GetType().Name}: {ex.Message}");
            if (ex is System.ComponentModel.Win32Exception { NativeErrorCode: 623 }) // ERROR_ILLEGAL_DLL_RELOCATION
                throw new InvalidOperationException($"Windows wouldn't start {name}: Mandatory ASLR is set to block programs that can't be moved in memory, and the game is one. Windows Security > App & browser control > Exploit protection > Program settings can make an exception for {name}.");
            if (Platform.Mac)
                throw new InvalidOperationException($"macOS wouldn't start {name}: {ex.Message} If it was downloaded, clear its quarantine: xattr -dr com.apple.quarantine on the GT4-ReGPU-Mac folder (README-MAC.md).");
            throw new InvalidOperationException($"Windows wouldn't start {name}: {ex.Message} An antivirus that blocks the game can cause this.");
        }
        if (p is null) { LauncherLog.Note("launch: no process"); throw new InvalidOperationException($"{(Platform.Mac ? "macOS" : "Windows")} didn't start {name}."); }
        using (p)
        {
            LauncherLog.Note($"launch: started, pid {p.Id}");
            var exited = await Task.Run(() => p.WaitForExit(5000));
            if (!exited) { running?.Invoke(p); return; }
            var code = unchecked((uint)p.ExitCode);
            var fatal = LastFatal(log, started);
            LauncherLog.Note($"launch: the game closed after {(DateTime.Now - started).TotalSeconds:0.0} s, exit code 0x{code:X8}{(fatal is null ? "" : ", " + fatal)}");
            // Linux: the exit code is Proton's or Wine's, and what went wrong is in their output
            if (Platform.Linux)
                throw new InvalidOperationException(fatal is not null ? $"{game} stopped: {fatal}"
                    : $"{game} closed straight away (exit code {p.ExitCode}). What Proton or Wine said is in proton.log beside gt4pc.exe{RunnerTail(runnerLog)}\n\nIf it keeps happening, try Older renderer on the Graphics tab.");
            var message = fatal is not null ? $"{game} stopped: {fatal}" : Platform.Mac ? $"{game} closed straight away (exit code {p.ExitCode}). Send a report from Report a bug." : code switch
            {
                0xC0000135 => $"{game} couldn't start: a Windows component it needs is missing (exit code 0xC0000135).",
                0xC000007B => $"{game} couldn't start: a damaged or wrong-architecture system file (exit code 0xC000007B).",
                0xC0000005 => $"{game} crashed while starting (exit code 0xC0000005). Send a report from Report a bug.",
                _ => $"{game} closed straight away (exit code 0x{code:X8}). Send a report from Report a bug.",
            };
            if (fallback && !Platform.Mac) message += " If it keeps happening, turn on Older renderer (Options, Graphics, Advanced, Fixes).";
            throw new InvalidOperationException(message);
        }
    }

    /// <summary>The last lines of Proton's or Wine's output, for an error message.</summary>
    static string RunnerTail(string file)
    {
        try
        {
            var lines = File.ReadAllLines(file).Where(l => l.Trim().Length > 0).TakeLast(3).ToArray();
            return lines.Length == 0 ? "." : ":\n" + string.Join("\n", lines);
        }
        catch { return "."; }
    }

    /// <summary>The FATAL line of a gt4.log written since <paramref name="since"/>, if any.</summary>
    static string? LastFatal(string log, DateTime since)
    {
        try
        {
            if (!File.Exists(log) || File.GetLastWriteTime(log) < since.AddSeconds(-2)) return null;
            using var f = new FileStream(log, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            using var r = new StreamReader(f);
            string? line, fatal = null;
            while ((line = r.ReadLine()) is not null)
                if (line.Contains("FATAL: ")) fatal = line[(line.IndexOf("FATAL: ") + 7)..];
            return fatal;
        }
        catch { return null; }
    }
}

/// <summary>launcher.log beside gt4.log: what the launcher did to start the game (kept to the last 64 KB).</summary>
public static class LauncherLog
{
    public static string File => Path.Combine(Paths.GameDir, "launcher.log");
    static readonly object Gate = new();

    public static void Note(string line)
    {
        try
        {
            lock (Gate)
            {
                if (System.IO.File.Exists(File) && new FileInfo(File).Length > 64 * 1024)
                {
                    var keep = System.IO.File.ReadAllText(File);
                    System.IO.File.WriteAllText(File, keep[(keep.Length / 2)..]);
                }
                System.IO.File.AppendAllText(File, $"[{DateTime.Now:yyyy-MM-dd HH:mm:ss}] {line}{Environment.NewLine}");
            }
        }
        catch { } // a log that can't be written must not stop the launch
    }

    /// <summary>The last few KB, for a report.</summary>
    public static string? Tail(int bytes = 8192)
    {
        try
        {
            if (!System.IO.File.Exists(File)) return null;
            var text = System.IO.File.ReadAllText(File);
            return text.Length > bytes ? text[^bytes..] : text;
        }
        catch { return null; }
    }
}
