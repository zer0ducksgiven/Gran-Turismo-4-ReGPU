// What the launcher keeps of the built-in mods in gt4.ini: read, changed, written, and everything else in the file left alone.
// And the installed mods (ModTests.cs), and what the first start stands on (StartTests.cs).
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text.Json;
using GT4Launcher;

static class Tests
{
    static int _bad;
    static void Same<T>(T want, T got, string what)
    {
        if (EqualityComparer<T>.Default.Equals(want, got)) return;
        _bad++;
        Console.WriteLine($"{what}: want {want}, got {got}");
    }
    static string Line(string file, string key) => File.ReadLines(file).FirstOrDefault(l => l.StartsWith(key + " =")) ?? "";

    // The page's process gets what keeps it off the graphics card; a program the launcher starts (the game) doesn't.
    static void PageVariables()
    {
        foreach (var (name, _) in Platform.PageVariables) unsetenv(name); // (not .NET's own: that takes its copy of them all)
        Platform.PageOnTheProcessor();
        foreach (var name in new[] { "WEBKIT_DISABLE_DMABUF_RENDERER", "WEBKIT_DISABLE_COMPOSITING_MODE", "LIBGL_ALWAYS_SOFTWARE", "WEBKIT_SKIA_ENABLE_CPU_RENDERING" })
        {
            Same("1", Marshal.PtrToStringUTF8(getenv(name)) ?? "", $"{name} for the page");
            using var p = Process.Start(new ProcessStartInfo("printenv", name) { RedirectStandardOutput = true, UseShellExecute = false })!;
            Same("", p.StandardOutput.ReadToEnd().Trim(), $"{name} for the game");
        }
    }
    [DllImport("libc")] static extern IntPtr getenv(string name);
    [DllImport("libc")] static extern int unsetenv(string name);

    // The launcher is open while something is changed in the game: a save from the page keeps that, and changes only its own.
    static void FromPage(string file, JsonSerializerOptions web)
    {
        File.WriteAllText(file, "pad_layout = forza\ndriving_aids = off\ngrid_cars = 8\nmemory_card = mine\n");
        var shown = JsonSerializer.SerializeToNode(GameSettings.Load(file), web)!;
        File.WriteAllText(file, "pad_layout = custom\npad_buttons = cross:shift_up l1:none evil#\nwheel_buttons = original\ndriving_aids = tcs\ngrid_cars = 8\nmemory_card = other\n");
        var page = shown.DeepClone();
        page["gridCars"] = 12;
        GameSettings.FromPage(new System.Text.Json.Nodes.JsonObject { ["settings"] = page.DeepClone(), ["shown"] = shown.DeepClone() }, web, file).Save(file);
        Same("grid_cars = 12", Line(file, "grid_cars"), "changed on the page");
        Same("pad_layout = custom", Line(file, "pad_layout"), "the layout changed in the game");
        Same("pad_buttons = cross:shift_up l1:none", Line(file, "pad_buttons"), "its buttons");
        Same("wheel_buttons = original", Line(file, "wheel_buttons"), "the wheel's");
        Same("driving_aids = tcs", Line(file, "driving_aids"), "the driving aids changed in the game");
        Same("memory_card = other", Line(file, "memory_card"), "the card");
        page["padLayout"] = "shoulder";
        GameSettings.FromPage(new System.Text.Json.Nodes.JsonObject { ["settings"] = page, ["shown"] = shown }, web, file).Save(file);
        Same("pad_layout = shoulder", Line(file, "pad_layout"), "the layout chosen on the page");
        foreach (var layout in new[] { "auto", "modern" })
        {
            File.WriteAllText(file, $"pad_layout = {layout}\n");
            GameSettings.Load(file).Save(file);
            Same("pad_layout = " + layout, Line(file, "pad_layout"), "the layout as the game wrote it");
        }
        File.WriteAllText(file, "race_gauge = console\n");
        Same("arc", GameSettings.Load(file).RaceGauge, "the gauge of up to 0.9.11");
        File.WriteAllText(file, "disc = x\n");
        GameSettings.Load(file).Save(file);
        Same("", Line(file, "pad_layout"), "no layout chosen: the save's own is kept");
    }

    // The disc image: from gt4.ini's folder when it is in there (the folder moves with it), in full anywhere else.
    static void DiscPath()
    {
        var top = Directory.CreateTempSubdirectory("gt4disc").FullName;
        string game = Path.Combine(top, "game"), moved = Path.Combine(top, "moved"), beside = Path.Combine(top, "game2", "gt4.iso");
        var file = Path.Combine(game, "gt4.ini");
        Directory.CreateDirectory(game);
        foreach (var (disc, line) in new[] { (Path.Combine(game, "gt4 (1.01).iso"), "gt4 (1.01).iso"), (Path.Combine(game, "discs", "gt4.iso"), "discs/gt4.iso"),
            (Path.Combine(game, "..gt4.iso"), "..gt4.iso"), (beside, beside), (Path.Combine(top, "gt4.iso"), Path.Combine(top, "gt4.iso")) })
        {
            File.WriteAllText(file, "");
            var s = GameSettings.Load(file);
            s.Disc = disc;
            s.Save(file);
            Same("disc = " + line, Line(file, "disc"), "the disc's line");
            Same(disc, GameSettings.Load(file).Disc, "the disc read back");
        }
        File.WriteAllText(file, "disc = discs\\gt4.iso\n");
        Same(Path.Combine(game, "discs", "gt4.iso"), GameSettings.Load(file).Disc, "written by hand");
        Directory.Move(game, moved);
        Same(Path.Combine(moved, "discs", "gt4.iso"), GameSettings.Load(Path.Combine(moved, "gt4.ini")).Disc, "the folder moved");
        File.WriteAllText(Path.Combine(moved, "gt4.ini"), "look_camera = true\n");
        Same("", GameSettings.Load(Path.Combine(moved, "gt4.ini")).Disc, "no disc yet");
        Directory.Delete(top, true);
    }

    // The soundtrack: the disc's own unless the file says the European disc's, whose image only europe.pick changes.
    static void Soundtrack(JsonSerializerOptions web)
    {
        var file = Path.GetTempFileName();
        File.WriteAllText(file, "soundtrack = japan\n");
        Same("usa", GameSettings.Load(file).Soundtrack, "a soundtrack there isn't");
        File.WriteAllText(file, "soundtrack = europe\neurope_disc = /games/gt4 (Europe).iso\n");
        var shown = JsonSerializer.SerializeToNode(GameSettings.Load(file), web)!;
        var page = shown.DeepClone();
        page["soundtrack"] = "usa";
        page["europeDisc"] = "/games/other.iso";
        GameSettings.FromPage(new System.Text.Json.Nodes.JsonObject { ["settings"] = page, ["shown"] = shown }, web, file).Save(file);
        Same("soundtrack = usa", Line(file, "soundtrack"), "the American soundtrack again");
        Same("europe_disc = /games/gt4 (Europe).iso", Line(file, "europe_disc"), "the European disc stays known");
        File.Delete(file);
    }

    static int Main(string[] args)
    {
        if (CampaignTests.Stands(args)) return CampaignTests.Stand(args); // (as gt4pc: CampaignTests.cs)
        if (args is ["campaigns"]) // a run of its own, started below
        {
            CampaignTests.Run(Same);
            Console.WriteLine(_bad == 0 ? "campaigns: all right" : $"campaigns: {_bad} wrong");
            return _bad == 0 ? 0 : 1;
        }
        if (args is ["running"]) // Windows only (RunningTests.cs)
        {
            RunningTests.Run(Same);
            Console.WriteLine(_bad == 0 ? "running: all right" : $"running: {_bad} wrong");
            return _bad == 0 ? 0 : 1;
        }
        if (OperatingSystem.IsLinux()) PageVariables(); // (first of all: before .NET has its copy of the variables)
        ModTests.Run(args[0], Same); // (first: it says where the game's folder is)
        using (var campaigns = Process.Start(new ProcessStartInfo(Environment.ProcessPath!, ["campaigns"]) { UseShellExecute = false })!)
        {
            campaigns.WaitForExit();
            Same(0, campaigns.ExitCode, "campaigns (CampaignTests.cs)");
        }
        var file = Path.GetTempFileName();
        File.WriteAllText(file, "# mine\nrygar = true\nrygar_off = Payouts, qualifying,, bad key\nrygar_on = Gearbox,, bad key\nrygar_gearbox_wear = off\nrygar_penalty_s = 7\nrygar_dq_g = 4.5\nrygar_payout = 1.5 # half more\nsome_key = kept\n");
        var s = GameSettings.Load(file);
        Same(true, s.Rygar, "on");
        Same(true, s.RygarWarningSeen, "existing user with Rygar Edition on skips the warning modal");
        Same("payouts,qualifying", s.RygarOff, "off");
        Same("gearbox", s.RygarOn, "on, though off as shipped");
        Same("dq_g=4.5 gearbox_wear=off payout=1.5 penalty_s=7", string.Join(" ", s.RygarValues.OrderBy(v => v.Key).Select(v => $"{v.Key}={v.Value}")), "values");

        // through the page and back (Bridge.cs), one value changed and one back at its normal
        var web = new JsonSerializerOptions(JsonSerializerDefaults.Web);
        Soundtrack(web);
        var text = JsonSerializer.Serialize(s, web).Replace("\"penalty_s\":\"7\"", "\"penalty_s\":\"3\"").Replace(",\"payout\":\"1.5\"", "");
        s = JsonSerializer.Deserialize<GameSettings>(text, web)!;
        s.RygarValues["evil\nkey"] = "1";
        s.RygarValues["weather"] = "1 # x";
        s.Rygar = false;
        s.Save(file);
        Same("rygar = false", Line(file, "rygar"), "switched off");
        Same("rygar_warning_seen = true", Line(file, "rygar_warning_seen"), "warning flag persisted");
        Same("rygar_off = payouts,qualifying", Line(file, "rygar_off"), "off is kept");
        Same("rygar_on = gearbox", Line(file, "rygar_on"), "on is kept");
        Same("rygar_gearbox_wear = off", Line(file, "rygar_gearbox_wear"), "its option too");
        Same("rygar_penalty_s = 3", Line(file, "rygar_penalty_s"), "changed");
        Same("rygar_dq_g = 4.5", Line(file, "rygar_dq_g"), "kept");
        Same("", Line(file, "rygar_payout"), "back at its normal value");
        Same("", Line(file, "rygar_weather"), "not a value");
        Same("some_key = kept", Line(file, "some_key"), "not ours");
        Same("# mine", File.ReadLines(file).First(), "the comment");
        Same(false, File.ReadAllText(file).Contains("evil"), "a key of another kind");
        File.WriteAllText(file, "disc = x\n");
        Same(false, GameSettings.Load(file).Rygar, "off in a gt4.ini from before it");
        Same(false, GameSettings.Load(file).RygarWarningSeen, "warning not yet seen when Rygar Edition was off");
        Same("", GameSettings.Load(file).RygarOn, "nothing that is off as shipped is on by itself");
        Same(false, new GameSettings().Rygar, "off for a new player");
        Same(false, new GameSettings().RygarWarningSeen, "warning not yet seen for a new player");
        File.WriteAllText(file, "rygar = true\nrygar_warning_seen = false\n");
        var explicitUnseen = GameSettings.Load(file);
        Same(false, explicitUnseen.RygarWarningSeen, "explicit rygar_warning_seen = false is respected");
        Same(false, explicitUnseen.RygarValues.ContainsKey("warning_seen"), "warning flag stays out of RygarValues");
        s.Save(file);
        var again = File.ReadAllText(file);
        GameSettings.Load(file).Save(file);
        Same(again, File.ReadAllText(file), "saved twice");
        FromPage(file, web);
        DiscPath();
        StartTests.Run(web, Same);
        SaveInfoTests.Run((w, g, what) => Same(w, g, what));
        File.Delete(file);
        Console.WriteLine(_bad == 0 ? "settings: all right" : $"settings: {_bad} wrong");
        return _bad == 0 ? 0 : 1;
    }
}
