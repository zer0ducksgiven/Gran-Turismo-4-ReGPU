using GT4Launcher;
using System.Text.Json;

var dir = Directory.CreateTempSubdirectory("gt4-profile-test");
var path = Path.Combine(dir.FullName, "gt4.ini");
void Check(bool ok, string description)
{
    if (!ok) throw new Exception(description);
}
GameSettings Read(string text)
{
    File.WriteAllText(path, text);
    return GameSettings.Load(path);
}
try
{
    void CheckEnhanced(GameSettings fresh)
    {
        Check(fresh.Profile == "enhanced" && fresh.PhysicsHz == 360 && fresh.MenuFps == 180 && fresh.NativeLines && fresh.RenderScale == 0 && !fresh.FrameInterpolation, "enhanced timing");
        Check(fresh.Aspect == "native" && fresh.Ultrawide && fresh.TexturePacks && !fresh.Deflicker && fresh.Clarity && fresh.SharpUi && fresh.CarDetail == "high", "enhanced image");
        Check(fresh.ClearSound && fresh.ChaseCamera && fresh.LookCamera && fresh.TriggerEffects && fresh.ShowroomRotate, "controls and filter");
        Check(!fresh.Tonemap && !fresh.SharpTextures && fresh.Msaa == 0, "optional effects");
    }
    CheckEnhanced(new GameSettings());
    CheckEnhanced(GameSettings.Load(path));
    CheckEnhanced(Read("disc = GT4.iso\n"));
    CheckEnhanced(Read("settings_version = 4\nwidth = 1024\n"));
    CheckEnhanced(Read("profile = unknown\n"));
    CheckEnhanced(Read("profile = enhanced\n"));
    var hd = Read("profile = original_hd\n");
    Check(hd.PhysicsHz == 60 && hd.MenuFps == 60 && hd.Aspect == "4:3" && hd.NativeLines && hd.RenderScale == 0 && hd.Deflicker && !hd.SharpUi && !hd.LookCamera, "explicit Original HD");
    Check(Read("settings_version = 3\n").PhysicsHz == 360, "legacy implicit values");
    Check(Read("menu_fps = 120\n").MenuFps == 120 && Read("menu_fps = 999\n").MenuFps == 240 && Read("menu_fps = x\n").MenuFps == 60, "menu frame rate");
    var old = Read("settings_version = 3\nphysics_hz = 60\nsound_filter = ps2\nlook_camera = false\nmsaa = 4\ncustom_key = test\n");
    old.Save(path);
    var saved = GameSettings.Load(path);
    Check(saved.Profile == "enhanced" && saved.PhysicsHz == 60 && saved.Clarity && saved.ChaseCamera && !saved.LookCamera && !saved.ClearSound, "legacy overrides");
    Check(saved.Msaa == 4 && File.ReadAllText(path).Contains("custom_key = test"), "retain other preferences");
    var custom = Read("physics_hz = 120\nprofile = enhanced\nprofile = original\nsharp_ui = true\n");
    Check(custom.PhysicsHz == 120 && custom.SharpUi && custom.RenderScale == 1 && !custom.NativeLines, "profile before overrides, last profile wins");
    foreach (var name in new[] { "original", "original_hd", "enhanced" })
    {
        var s = Read($"profile = {name}\n");
        s.Save(path);
        var loaded = GameSettings.Load(path);
        Check(loaded.Profile == name && loaded.PhysicsHz == s.PhysicsHz && loaded.NativeLines == s.NativeLines && loaded.RenderScale == s.RenderScale, name);
        var patch = JsonSerializer.SerializeToElement(GameSettings.ProfilePatch(name), JsonSerializerOptions.Web);
        Check(patch.GetProperty("profile").GetString() == name && !patch.TryGetProperty("disc", out _) && !patch.TryGetProperty("resolution", out _), "preset scope");
        var actual = JsonSerializer.SerializeToElement(loaded, JsonSerializerOptions.Web);
        foreach (var field in patch.EnumerateObject())
            Check(JsonElement.DeepEquals(field.Value, actual.GetProperty(field.Name)), $"{name} round trip of {field.Name}");
    }
    // everyone's settings go back to their preset's once, and the page says so; what isn't the preset's stays
    foreach (var name in new[] { "original", "original_hd", "enhanced" })
    {
        const string mine = "disc = C:/my disc.iso\nmemory_card = mine\nwidth = 2560\nheight = 1440\nfullscreen = true\nvsync = false\nmax_fps = 144\nold_renderer = true\nwheel_rotation = 540\nffb_gain = 70\npad_layout = forza\n" +
            "grid_cars = 16\nvspec = true\nevo_off = auction\nrygar = true\nrygar_penalty_s = 7\nlauncher_setup = true\nlauncher_music = 10\ncustom_key = test\n";
        const string bad = "# lighting\nhdr = true\nhdr_peak = 800\nhdr_highlights = 9\nhdr_paper_white = 300\nvibrance = 1\nwide_gamut = 1\nss_lighting = true\nss_lighting_strength = 2\nss_lighting_radius = 3\nss_shadows = false\npaint_coat = 1\nrt_shadows = true\n";
        var text = $"settings_version = 4\nprofile = {name}\n" + mine + bad + "tonemap = true\nmsaa = 8\nsharp_textures = true\nmenu_fps = 240\n";
        var before = Read(text);
        Check(before.SettingsReset == 0 && before.LauncherNotice == "", "not reset yet");
        Check(GameSettings.ResetOnce(JsonSerializerOptions.Web, path), "reset");
        var after = GameSettings.Load(path);
        Check(after.SettingsReset == GameSettings.Resets && after.LauncherNotice == "reset", "the notice");
        Check(File.ReadAllText(path + ".before-reset") == text, "the file as it was");
        var preset = JsonSerializer.SerializeToElement(GameSettings.ProfilePatch(name), JsonSerializerOptions.Web);
        JsonElement was = JsonSerializer.SerializeToElement(before, JsonSerializerOptions.Web), now = JsonSerializer.SerializeToElement(after, JsonSerializerOptions.Web);
        foreach (var field in now.EnumerateObject())
        {
            if (field.Name is "settingsReset" or "launcherNotice") continue;
            Check(JsonElement.DeepEquals(field.Value, preset.TryGetProperty(field.Name, out var p) ? p : was.GetProperty(field.Name)), $"{name}: {field.Name} after the reset");
        }
        var left = File.ReadAllLines(path);
        foreach (var line in bad.Split('\n').Where(l => l.Contains('=')))
            Check(!left.Any(l => l.StartsWith(line.Split(' ')[0] + " =")), "taken out: " + line);
        Check(left.Contains("custom_key = test") && left.Contains("# lighting"), "the rest of the file");
        // only once: what is chosen afterwards stays, and so does the notice having been read
        after.Msaa = 4; after.LauncherNotice = ""; after.Save(path);
        Check(!GameSettings.ResetOnce(JsonSerializerOptions.Web, path), "only once");
        after = GameSettings.Load(path);
        Check(after.Msaa == 4 && after.LauncherNotice == "", "chosen again");
    }
    // the page can't bring back an unreset file, and a new player has nothing reset
    Read("msaa = 8\n");
    var page = JsonSerializer.SerializeToNode(GameSettings.Load(path), JsonSerializerOptions.Web)!;
    page["settingsReset"] = 1;
    Check(GameSettings.FromPage(new System.Text.Json.Nodes.JsonObject { ["settings"] = page }, JsonSerializerOptions.Web, path).SettingsReset == 0, "the page leaves the reset alone");
    foreach (var none in new[] { "", "disc = GT4.iso\n", "settings_version = 4\ndisc = GT4.iso\nmemory_card = port0\n" })
    {
        Read(none).Save(path);
        Check(!GameSettings.ResetOnce(JsonSerializerOptions.Web, path) && GameSettings.Load(path).LauncherNotice == "", "a new player");
    }
    Console.WriteLine("Launcher profile tests passed");
}
finally { dir.Delete(true); }
