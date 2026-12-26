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

    static void CheckDiagnostics()
    {
        var lines = new List<string> {
            @"[ 0.001] launch: --boot D:\Private\secret.iso",
            "[ 0.002] diagnostics: requested msaa=4 ss_lighting=1",
            "[ 0.003] diagnostics: resolved msaa=0 ss_lighting=0 width=1920 height=1080 vspec=1 disc=secret unknown=77 max_fps=NaN",
            "[ 0.004] diagnostics: updated width=1280",
            "[ 0.005] diagnostics: rygar_option payout=2",
            "[ 0.006] Z-tune: auction is off",
            "[ 0.007] rygar: Rygar Edition is on, without dealer, secret",
            "[ 0.008] diagnostics: card_error=0 retail_data=1 retail_garage=0 specii_data=0 specii_garage=0",
            "[ 0.009] event: race: loading: course tsukuba, event sample_entry_6, 6 cars",
            "[ 0.010] event: race: starts: 6 cars: ka_01 secret",
            "[ 0.011] crash: frame  1 gt4pc.exe+ABC",
            "[ 0.012] crash: frame  2 secret.dll+ABC",
            "[ 0.013] crash: code 0xC0000005 at eip 0xDEADBEEF",
            "[ 0.014] diagnostics: import_kind=1 secret=4",
        };
        for (int i = 0; i < 200; ++i)
        {
            lines.Add("[ 5.000] event: mode: menu");
            lines.Add("[ 5.001] diagnostics: frames=123 fps=60.00 p99_ms=17 over_33ms=1 vsync=1");
        }
        var text = Diagnostics.Build(lines, false, "1.0");
        var d = JsonDocument.Parse(text).RootElement;
        Same(false, text.Contains("secret") || text.Contains("DEADBEEF") || text.Contains("unknown\":") || text.Contains("max_fps"), "unknown fields and private strings excluded");
        Same(4, d.GetProperty("requestedOverrides").GetProperty("msaa").GetInt32(), "requested MSAA");
        Same(0, d.GetProperty("settings").GetProperty("msaa").GetInt32(), "resolved MSAA");
        Same(1280, d.GetProperty("settings").GetProperty("width").GetInt32(), "in-game changes");
        Same(2, d.GetProperty("rygarOptions").GetProperty("payout").GetInt32(), "module option");
        Same("auction", d.GetProperty("evoOff")[0].GetString(), "Z-tune feature");
        Same("dealer", d.GetProperty("rygarOff")[0].GetString(), "Rygar feature");
        Same("0", d.GetProperty("runtime").GetProperty("retail_garage").GetString(), "missing garage");
        Same("ka_01", d.GetProperty("race").GetProperty("firstCar").GetString(), "race retained separately");
        Same(128, d.GetProperty("events").GetArrayLength(), "bounded events");
        Same(12, d.GetProperty("performance").GetArrayLength(), "bounded samples");
        Same(1, d.GetProperty("stack").GetArrayLength(), "game offsets only");
        Same("0xC0000005", d.GetProperty("exit").GetString(), "exception code");
    }

    static int Main(string[] args)
    {
        if (args is ["--diagnostics", var path])
        {
            Console.WriteLine(Diagnostics.Build(File.ReadLines(path), false, Updater.LauncherVersion));
            return 0;
        }
        if (args is ["--local-report", var log])
        {
            if (Environment.GetEnvironmentVariable("GT4_REPORTS_URL") != "http://127.0.0.1:8787/v2/report")
                throw new InvalidOperationException("Use only with the local reports receiver.");
            var temp = Directory.CreateTempSubdirectory();
            try
            {
                Environment.SetEnvironmentVariable("GT4_LAUNCHER_EXE", Path.Combine(temp.FullName, "gt4pc.exe"));
                File.Copy(log, Paths.Log);
                File.SetLastWriteTimeUtc(Paths.Log, DateTime.UtcNow.AddMinutes(-1));
                Reports.Latest = new Reports.Attempt(DateTime.UtcNow, false, "failed");
                var failed = JsonDocument.Parse(Reports.LogPreview()!).RootElement;
                if (failed.GetProperty("settings").EnumerateObject().Any() || failed.GetProperty("runtime").GetProperty("launch").GetString() != "failed")
                    throw new Exception("old session attached to failed launch");
                Reports.Latest = null;
                var preview = Reports.LogPreview() ?? throw new Exception("missing preview");
                File.WriteAllText(Paths.Log, "[1.000] diagnostics: resolved width=9999");
                var id = Reports.SendBugAsync("Local test", "Check the game session", "sample@example.test", true).GetAwaiter().GetResult();
                Console.WriteLine(id);
                Console.WriteLine(preview);
                return 0;
            }
            finally { temp.Delete(true); }
        }
        CheckDiagnostics();
        if (OperatingSystem.IsLinux()) PageVariables(); // (first of all: before .NET has its copy of the variables)
        ModTests.Run(args[0], Same); // (first: it says where the game's folder is)
        var file = Path.GetTempFileName();
        File.WriteAllText(file, "# mine\nrygar = true\nrygar_off = Payouts, qualifying,, bad key\nrygar_penalty_s = 7\nrygar_dq_g = 4.5\nrygar_payout = 1.5 # half more\nsome_key = kept\n");
        var s = GameSettings.Load(file);
        Same(true, s.Rygar, "on");
        Same("payouts,qualifying", s.RygarOff, "off");
        Same("dq_g=4.5 payout=1.5 penalty_s=7", string.Join(" ", s.RygarValues.OrderBy(v => v.Key).Select(v => $"{v.Key}={v.Value}")), "values");

        // through the page and back (Bridge.cs), one value changed and one back at its normal
        var web = new JsonSerializerOptions(JsonSerializerDefaults.Web);
        var text = JsonSerializer.Serialize(s, web).Replace("\"penalty_s\":\"7\"", "\"penalty_s\":\"3\"").Replace(",\"payout\":\"1.5\"", "");
        s = JsonSerializer.Deserialize<GameSettings>(text, web)!;
        s.RygarValues["evil\nkey"] = "1";
        s.RygarValues["weather"] = "1 # x";
        s.Rygar = false;
        s.Save(file);
        Same("rygar = false", Line(file, "rygar"), "switched off");
        Same("rygar_off = payouts,qualifying", Line(file, "rygar_off"), "off is kept");
        Same("rygar_penalty_s = 3", Line(file, "rygar_penalty_s"), "changed");
        Same("rygar_dq_g = 4.5", Line(file, "rygar_dq_g"), "kept");
        Same("", Line(file, "rygar_payout"), "back at its normal value");
        Same("", Line(file, "rygar_weather"), "not a value");
        Same("some_key = kept", Line(file, "some_key"), "not ours");
        Same("# mine", File.ReadLines(file).First(), "the comment");
        Same(false, File.ReadAllText(file).Contains("evil"), "a key of another kind");
        File.WriteAllText(file, "disc = x\n");
        Same(false, GameSettings.Load(file).Rygar, "off in a gt4.ini from before it");
        Same(false, new GameSettings().Rygar, "off for a new player");
        s.Save(file);
        var again = File.ReadAllText(file);
        GameSettings.Load(file).Save(file);
        Same(again, File.ReadAllText(file), "saved twice");
        FromPage(file, web);
        DiscPath();
        StartTests.Run(web, Same);
        File.Delete(file);
        Console.WriteLine(_bad == 0 ? "settings: all right" : $"settings: {_bad} wrong");
        return _bad == 0 ? 0 : 1;
    }
}
