// What the launcher keeps of the built-in mods in gt4.ini: read, changed, written, and everything else in the file left alone.
// And the installed mods (ModTests.cs).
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

    static int Main(string[] args)
    {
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
        File.Delete(file);
        Console.WriteLine(_bad == 0 ? "settings: all right" : $"settings: {_bad} wrong");
        return _bad == 0 ? 0 : 1;
    }
}
