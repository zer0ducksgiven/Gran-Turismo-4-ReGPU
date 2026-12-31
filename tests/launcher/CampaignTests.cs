// Campaigns (Campaigns.cs, and their part of Mods.cs). This program stands for gt4pc.exe: a copy of it in a game folder
// made for the test speaks the campaign helper's protocol (--campaign-editor) and plays the game (--boot), so the
// launcher's own way of starting both is what is tested. A run of its own, for Paths.Exe is set once: settings campaigns.
using System.Diagnostics;
using System.IO.Compression;
using System.Reflection;
using System.Text.Json;
using System.Text.Json.Nodes;
using GT4Launcher;

static class CampaignTests
{
    // ---- as gt4pc

    public static bool Stands(string[] args) => args.Length > 0 && args[0] is Campaigns.HelperArg or "--boot";

    public static int Stand(string[] args)
    {
        if (args[0] == "--boot") return Boot();
        var mods = Platform.HostPath(args[2]);
        using var input = new StreamReader(Console.OpenStandardInput(), new System.Text.UTF8Encoding(false));
        using var output = new StreamWriter(Console.OpenStandardOutput(), new System.Text.UTF8Encoding(false)) { AutoFlush = true, NewLine = "\n" };
        while (input.ReadLine() is { } line)
        {
            var ask = JsonNode.Parse(line)!.AsObject();
            int id = ask["id"]!.GetValue<int>();
            var cmd = ask["cmd"]!.GetValue<string>();
            var row = ask["row"]?.GetValue<int>() ?? 0;
            if (cmd == "press" && row == 99) return 3;           // a crash
            if (cmd == "press" && row == 98) Thread.Sleep(60000); // a hang
            // what the launcher has to pass over
            output.WriteLine("a log line");
            output.WriteLine("{ not json");
            output.WriteLine(new JsonObject { ["id"] = id - 1, ["ok"] = true }.ToJsonString());
            Console.Error.WriteLine(new string('e', 8000));
            var reply = new JsonObject { ["id"] = id, ["ok"] = true };
            if (cmd == "press" && row == 97) { reply["ok"] = false; reply["error"] = "That can't be done."; }
            else if (cmd == "campaigns")
                reply["campaigns"] = new JsonArray([.. Directory.EnumerateDirectories(mods).SelectMany(m => Campaigns.In(m)).Select(c => (JsonNode)new JsonObject
                    { ["id"] = c.Id, ["name"] = c.Name, ["playable"] = c.Id != "broken", ["problem"] = c.Id == "broken" ? "Requires another disc." : "", ["error"] = "" })]);
            else reply["view"] = new JsonObject { ["rev"] = 1, ["sent"] = cmd, ["pid"] = Environment.ProcessId, ["value"] = ask["value"]?.DeepClone(), ["mods"] = mods };
            output.WriteLine(reply.ToJsonString());
        }
        return 0;
    }

    static int Boot()
    {
        string Env(string name) => Environment.GetEnvironmentVariable(name) ?? "";
        File.AppendAllText("boot.txt", $"{Env("GT4_CAMPAIGN")}|{Env("GT4_MEMCARD")}|{Env("GT4_CAMPAIGN_TEST")}\n");
        if (Env("GT4_MEMCARD") is { Length: > 0 } card) File.WriteAllText(Path.Combine(Platform.HostPath(card), "written"), "a save");
        Thread.Sleep(6500); // (a game that closes within 5 s is a failed start)
        return 0;
    }

    // ---- the tests

    static string _dir = "", _game = "";
    static Action<object?, object?, string> _same = null!;
    static void Same(object? want, object? got, string what) => _same(want, got, what);
    static string Fails(Action what)
    {
        try { what(); return ""; }
        catch (Exception x) when (x is ArgumentException or InvalidDataException or InvalidOperationException) { return x.Message; }
    }
    static string Fails(Func<Task> what) => Fails(() => what().GetAwaiter().GetResult());
    static T Wait<T>(Task<T> t) => t.GetAwaiter().GetResult();
    static JsonObject Ask(string cmd, int row = 0, string? value = null) =>
        Wait(Campaigns.Ask(new JsonObject { ["cmd"] = cmd, ["rev"] = 1, ["row"] = row, ["value"] = value }));
    static int Pid(JsonObject reply) => reply["view"]!["pid"]!.GetValue<int>();
    static bool Alive(int pid)
    {
        try { using var p = Process.GetProcessById(pid); return !p.WaitForExit(2000); }
        catch (ArgumentException) { return false; }
    }
    static string[] Boots => File.Exists(Path.Combine(_game, "boot.txt")) ? File.ReadAllLines(Path.Combine(_game, "boot.txt")) : [];

    static string Zip(string name, params (string Path, string Text)[] files)
    {
        var file = Path.Combine(_dir, name + ".zip");
        File.Delete(file);
        using var zip = ZipFile.Open(file, ZipArchiveMode.Create);
        foreach (var (path, text) in files)
        {
            using var w = new StreamWriter(zip.CreateEntry(path).Open());
            w.Write(text);
        }
        return file;
    }
    static string Add(string path)
    {
        Mods.Begin([path], Directory.Exists(path));
        var asked = "";
        while (true)
        {
            var r = Wait(Mods.Continue());
            if (r.GetType().GetProperty("ask")?.GetValue(r) is not { } ask) return asked + string.Join(", ", Mods.Reports.SelectMany(x => x.Warnings).Distinct());
            var kind = (string)ask.GetType().GetProperty("kind")!.GetValue(ask)!;
            asked += kind + "; ";
            Mods.Answer(kind, "", "yes");
        }
    }
    static string Files(string mod) => string.Join(", ", new DirectoryInfo(Path.Combine(_game, "mods", mod)).EnumerateFiles("*", SearchOption.AllDirectories)
        .Select(f => Path.GetRelativePath(Path.Combine(_game, "mods", mod), f.FullName).Replace('\\', '/')).Order(StringComparer.Ordinal));
    static string Installed => string.Join(", ", Directory.EnumerateDirectories(Paths.Mods).Select(d => Path.GetFileName(d)!).Order(StringComparer.Ordinal));
    static Mods.Mod Mod(string name) => ((IEnumerable<Mods.Mod>)Mods.State().GetType().GetProperty("mods")!.GetValue(Mods.State())!).First(m => m.Name == name);
    static string Campaign(string id, string name = "") => $"[campaign]\nformat = 1\nid = {id}\nname = {(name.Length > 0 ? name : id)}\ndiscs = SCUS-97328\n";
    static JsonArray Listed(out JsonObject all)
    {
        all = JsonSerializer.SerializeToNode(Wait(Campaigns.List()), new JsonSerializerOptions(JsonSerializerDefaults.Web))!.AsObject();
        return all["campaigns"]!.AsArray();
    }

    public static void Run(Action<object?, object?, string> same)
    {
        _same = same;
        _dir = Directory.CreateTempSubdirectory("gt4campaigns").FullName;
        _game = Path.Combine(_dir, "game");
        // this program, as the game
        foreach (var f in Directory.EnumerateFiles(AppContext.BaseDirectory, "*", SearchOption.AllDirectories))
        {
            var to = Path.Combine(_game, Path.GetRelativePath(AppContext.BaseDirectory, f));
            Directory.CreateDirectory(Path.GetDirectoryName(to)!);
            File.Copy(f, to);
        }
        var exe = Path.Combine(_game, Paths.ExeName);
        File.Copy(Path.Combine(_game, OperatingSystem.IsWindows() ? "settings.exe" : "settings"), exe, true);
        if (OperatingSystem.IsLinux())
        {
            // "wine" runs it as it is
            var wine = Path.Combine(_dir, "wine");
            File.WriteAllText(wine, "#!/bin/sh\nexec \"$@\"\n");
            File.SetUnixFileMode(wine, UnixFileMode.UserRead | UnixFileMode.UserExecute);
            File.SetUnixFileMode(exe, UnixFileMode.UserRead | UnixFileMode.UserExecute);
            // and the shader compiler the launcher asks for beside it: a PE file's first bytes (ShaderCompiler.Problem)
            var dll = new byte[0x200];
            "MZ"u8.CopyTo(dll);
            dll[0x3C] = 0x80;
            "PE\0\0"u8.CopyTo(dll.AsSpan(0x80));
            BitConverter.GetBytes((ushort)0x8664).CopyTo(dll, 0x84);
            File.WriteAllBytes(Path.Combine(_game, ShaderCompiler.Dll), dll);
            Environment.SetEnvironmentVariable("GT4_WINE", wine);
            Environment.SetEnvironmentVariable("PROTON", Path.Combine(_dir, "no-proton"));
        }
        var disc = Path.Combine(_dir, "gt4.iso");
        File.WriteAllText(disc, "");
        File.WriteAllText(Path.Combine(_game, "gt4.ini"), $"disc = {disc}\n");
        Environment.SetEnvironmentVariable("GT4_LAUNCHER_EXE", exe);
        try
        {
            Same(_game, Paths.GameDir, "the game's folder");
            Names();
            Setting();
            Installs();
            Helper(disc);
            Careers();
            Removing();
        }
        finally
        {
            Campaigns.Stop();
            for (int i = 0; i < 20 && Directory.Exists(_dir); i++)
                try { Directory.Delete(_dir, true); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { Thread.Sleep(500); }
        }
    }

    static void Names()
    {
        foreach (var good in new[] { "my_campaign", "club.grassroots", "a-1", new string('a', 96) }) Same(true, Campaigns.ValidId(good), "id " + good);
        foreach (var bad in new[] { "", ".a", "a.", "a..b", "A", "a/b", "a\\b", "..", "a b", new string('a', 97), null }) Same(false, Campaigns.ValidId(bad), "id " + bad);
        foreach (var good in new[] { "slot1", "slot42" }) Same(true, Campaigns.ValidSlot(good), good);
        foreach (var bad in new[] { "slot", "slot0", "slot01", "slot-1", "slot1/..", "port0", "..", "slot123456", null }) Same(false, Campaigns.ValidSlot(bad), "slot " + bad);
        Same(("a.b", "slot2"), Campaigns.Last("a.b/slot2"), "the last career");
        Same(null, Campaigns.Last("../slot2"), "not a campaign");
        Same(null, Campaigns.Last(""), "the disc's");
    }

    static void Setting()
    {
        var web = new JsonSerializerOptions(JsonSerializerDefaults.Web);
        var file = Path.Combine(_dir, "set.ini");
        File.WriteAllText(file, "last_campaign = club.one/slot3\n");
        var s = GameSettings.Load(file);
        Same("club.one/slot3", s.LastCampaign, "read");
        var page = JsonSerializer.SerializeToNode(s, web)!;
        page["lastCampaign"] = "";
        GameSettings.FromPage(new JsonObject { ["settings"] = page }, web, file).Save(file);
        Same("last_campaign = club.one/slot3", File.ReadLines(file).First(l => l.StartsWith("last_campaign")), "the settings page doesn't change it");
        s = GameSettings.Load(file);
        s.LastCampaign = "../../x";
        s.Save(file);
        Same("", GameSettings.Load(file).LastCampaign, "nothing else is written");
    }

    static void Installs()
    {
        // the disc's list of files, which the game gives, is a short one here
        var disc = GameSettings.Load().Disc;
        var all = new[] { "projects/slide/US/rtext.rt2", "race/a.bin" }.ToDictionary(p => p, StringComparer.OrdinalIgnoreCase);
        typeof(Mods).GetField("_volume", BindingFlags.NonPublic | BindingFlags.Static)!.SetValue(null, (ValueTuple<string, Dictionary<string, string>, ILookup<string, string>>?)
            (disc + "|" + File.GetLastWriteTimeUtc(disc).Ticks, all, all.Values.ToLookup(p => p[(p.LastIndexOf('/') + 1)..])));

        // as the editor exports one: a title in mod.ini, the ID as the folder
        var export = new (string, string)[] {
            ("club.one/mod.ini", "[mod]\nname = Grassroots Racing\nauthor = Club\n"), ("club.one/campaigns/club.one/campaign.ini", Campaign("club.one", "Grassroots Racing")),
            ("club.one/campaigns/club.one/progression.ini", "x"), ("club.one/campaigns/club.one/events/opener.ini", "x"), ("club.one/campaigns/club.one/definitions/tour.ini", "x"),
            ("club.one/campaigns/club.one/dealers/race/a.bin", "x"), ("club.one/campaigns/club.one/used/0.ini", "x"), ("club.one/campaigns/club.one/pictures/t.png", "x"),
            ("club.one/liveries/red/livery.ini", "x") };
        Same("", Add(Zip("export", export)), "the export: nothing odd");
        var files = "campaigns/club.one/campaign.ini, campaigns/club.one/dealers/race/a.bin, campaigns/club.one/definitions/tour.ini, campaigns/club.one/events/opener.ini, "
            + "campaigns/club.one/pictures/t.png, campaigns/club.one/progression.ini, campaigns/club.one/used/0.ini, liveries/red/livery.ini, mod.ini";
        Same("club.one", Installed, "in a folder of its ID");
        Same(files, Files("club.one"), "its whole tree");
        Same("Grassroots Racing", Mod("club.one").Title, "its title");
        Same("Campaign: Grassroots Racing.", Mod("club.one").About, "its details name it");
        Same("club.one", string.Join(",", Mod("club.one").Campaigns.Select(c => c.Id)), "and list it");
        Same(0, Mod("club.one").Files, "none of the disc's files is changed by it, whatever its folders are called");
        Same("replace; ", Add(Zip("export", export)), "an update asks first");

        // without a folder above it, with a file of the disc's and something else beside it
        Same("", Add(Zip("flat", ("campaigns/flat/campaign.ini", Campaign("flat")), ("projects/slide/US/rtext.rt2", "text"), ("readme.txt", "x"))), "one at the top");
        Same("campaigns/flat/campaign.ini, projects/slide/US/rtext.rt2, readme.txt", Files("flat"), "its files");
        Same(1, Mod("flat").Files, "one of them the disc's");
        Mods.Remove("flat");

        // several in a zip, and a folder
        Same("", Add(Zip("two", ("x/two_a/campaigns/two_a/campaign.ini", Campaign("two_a")), ("x/two_b/mod.ini", "name = Other"), ("x/two_b/campaigns/two_b/campaign.ini", Campaign("two_b")))), "two in a zip");
        Same("club.one, two_a, two_b", Installed, "each in its folder");
        Mods.Remove("two_a");
        Mods.Remove("two_b");
        var folder = Path.Combine(_dir, "made", "broken");
        Directory.CreateDirectory(Path.Combine(folder, "campaigns", "broken"));
        File.WriteAllText(Path.Combine(folder, "campaigns", "broken", "campaign.ini"), Campaign("broken"));
        Same("", Add(folder), "a folder");
        Same("broken, club.one", Installed, "installed");

        // a car mod with a campaign
        Same("", Add(Zip("car", ("Car Pack/cars/my_car.ini", "[car]\nlabel = my_car\n"), ("Car Pack/campaigns/car.pack/campaign.ini", Campaign("car.pack")), ("Car Pack/campaigns/car.pack/events/e.ini", "x"))), "a car and its campaign");
        Same("campaigns/car.pack/campaign.ini, campaigns/car.pack/events/e.ini, cars/my_car.ini", Files("Car Pack"), "both kept");
        Mods.Remove("Car Pack");

        // what is refused, with nothing written
        var before = Installed;
        foreach (var bad in new[] { "../evil/campaigns/e/campaign.ini", "e/campaigns/e/../../../evil.ini", "e/campaigns/../campaign.ini", "e\\..\\..\\evil.ini", "/e/campaigns/e/x.ini", "e/campaigns/e/x:y.ini" })
            Same(true, Fails(() => Add(Zip("bad", ("e/campaigns/e/campaign.ini", Campaign("e")), (bad, "x")))).Contains("unsafe"), "refused: " + bad);
        Same(true, Fails(() => Add(Zip("name", ("e/campaigns/e/campaign.ini", Campaign("e")), ("e/campaigns/e/x. /y.ini", "x")))).Contains("unsafe"), "a name Windows would change");
        Same(true, Fails(() => Add(Zip("big", ("e/campaigns/e/campaign.ini", Campaign("e")), ("e/campaigns/e/events/x.ini", new string('x', (1 << 20) + 1))))).Contains("too big"), "an ini too big");
        var link = Zip("link", ("e/campaigns/e/campaign.ini", Campaign("e")), ("e/campaigns/e/l.ini", "../../../gt4.ini"));
        using (var z = ZipFile.Open(link, ZipArchiveMode.Update)) z.GetEntry("e/campaigns/e/l.ini")!.ExternalAttributes = unchecked((int)0xA1FF0000);
        Same(true, Fails(() => Add(link)).Contains("link"), "a link in a zip");
        Same(before, Installed, "none of them installed");
        Same(false, File.Exists(Path.Combine(_game, "evil.ini")) || File.Exists(Path.Combine(_dir, "evil.ini")), "nor written outside");
    }

    static void Helper(string disc)
    {
        var first = Ask("view");
        Same("view", first["view"]!["sent"]!.GetValue<string>(), "the first page");
        Same(Paths.Mods, first["view"]!["mods"]!.GetValue<string>(), "the mods folder");
        Same(false, first.ContainsKey("id") || first.ContainsKey("ok"), "without the envelope");
        Same("Zoë", Ask("text", value: "Zoë")["view"]!["value"]!.GetValue<string>(), "UTF-8 both ways");
        Same(Pid(first), Pid(Ask("press", 1)), "one helper");
        Same(false, Game.Running, "the helper is no game");
        Same("That can't be done.", Fails(() => Ask("press", 97)), "a refusal");
        Same(Pid(first), Pid(Ask("back")), "after which it is still there");

        Same(true, Fails(() => Ask("press", 99)).Contains("stopped"), "a crash");
        var again = Ask("press", 2);
        Same(true, again["restarted"]!.GetValue<bool>(), "another is started");
        Same("view", again["view"]!["sent"]!.GetValue<string>(), "which isn't sent a row of the old one's page");
        Same(false, Pid(again) == Pid(first), "it is another");
        Same("press", Ask("press", 2)["view"]!["sent"]!.GetValue<string>(), "and then it is");

        var wait = Campaigns.Wait;
        Campaigns.Wait = TimeSpan.FromSeconds(2);
        Same(true, Fails(() => Ask("press", 98)).Contains("didn't answer"), "a hang");
        Campaigns.Wait = wait;
        Same(false, Alive(Pid(again)), "is ended");

        var one = Pid(Ask("view"));
        Campaigns.Stop();
        Same(false, Alive(one), "stopped");
        var two = Pid(Ask("view"));
        using (Campaigns.Hold())
        {
            Same(false, Alive(two), "ended for an update");
            Same(true, Fails(() => Ask("view")).Contains("updated"), "and not started meanwhile");
        }
        var three = Pid(Ask("view"));
        File.SetLastWriteTimeUtc(disc, DateTime.UtcNow.AddMinutes(1));
        var four = Pid(Ask("view"));
        Same(false, three == four, "another disc, another helper");
        Mods.Set("broken", false);
        Same(false, Alive(four), "the mods changed: ended");
        Mods.Set("broken", true);
        if (OperatingSystem.IsWindows() || OperatingSystem.IsLinux())
        {
            var five = Pid(Ask("view"));
            Game.EndHelpers();
            Same(false, Alive(five), "ended with the other helpers");
            Campaigns.Stop();
        }
    }

    static void Careers()
    {
        var saves = Path.Combine(Campaigns.SaveRoot, "SCUS-97328");
        // saves of a campaign that isn't installed
        Directory.CreateDirectory(Path.Combine(saves, "gone", "slot2"));
        File.WriteAllText(Path.Combine(saves, "gone", "slot2", "x"), "x");
        var list = Listed(out var all);
        Same("broken,club.one,gone", string.Join(",", list.Select(c => c!["id"]!.GetValue<string>()).Order()), "the campaigns");
        var gone = list.First(c => c!["id"]!.GetValue<string>() == "gone")!;
        Same(true, gone["missing"]!.GetValue<bool>() && !gone["playable"]!.GetValue<bool>(), "one is gone");
        Same("slot2", gone["slots"]![0]!["name"]!.GetValue<string>(), "with its save");
        Same("", all["last"]!.GetValue<string>(), "no career chosen");

        Same("Requires another disc.", Fails(() => Campaigns.Play("broken", null)), "one that can't be played");
        Same(true, Fails(() => Campaigns.Play("nothing", null)).Contains("isn't installed"), "one that isn't there");
        Same(true, Fails(() => Campaigns.Play("../x", null)).Length > 0, "not an ID");
        Same(true, Fails(() => Campaigns.Play("club.one", "../port0")).Length > 0, "not a slot");
        Same(0, Boots.Length, "nothing started");

        var helper = Pid(Ask("view"));
        var slot1 = Path.Combine(saves, "club.one", "slot1");
        Campaigns.Play("club.one", null).GetAwaiter().GetResult();
        Same($"club.one|{Platform.WinePath(slot1)}|", Boots[^1], "a new career");
        Same(false, Alive(helper), "the helper ends as the game starts");
        var after = JsonSerializer.SerializeToNode(Wait(Campaigns.List(ask: false)), new JsonSerializerOptions(JsonSerializerDefaults.Web))!;
        Same("club.one/slot1", after["last"]!.GetValue<string>(), "the list after it, without another helper");
        Same(true, after["campaigns"]!.AsArray().Any(c => c!["id"]!.GetValue<string>() == "club.one" && c["slots"]!.AsArray().Count == 1), "with the new save");
        Same("club.one/slot1", GameSettings.Load().LastCampaign, "remembered");
        Same(true, Fails(() => Campaigns.DeleteSave("club.one", "slot1")).Contains("running"), "not deleted while it plays");
        Idle();
        Game.Launch().GetAwaiter().GetResult();
        Same($"club.one|{Platform.WinePath(slot1)}|", Boots[^1], "Play starts it again");
        Idle();
        Campaigns.Play("club.one", null).GetAwaiter().GetResult();
        Same("club.one/slot2", GameSettings.Load().LastCampaign, "the next saved game");
        Idle();
        Same("slot1,slot2", string.Join(",", Campaigns.Slots("club.one").Select(s => s.Name)), "both");

        foreach (var (id, slot) in new[] { ("..", "slot1"), ("club.one", ".."), ("club.one/..", "slot1"), ("club.one", "slot9") })
            Same(true, Fails(() => Campaigns.DeleteSave(id, slot)).Length > 0, $"not deleted: {id} {slot}");
        var outside = Path.Combine(_dir, "outside");
        Directory.CreateDirectory(outside);
        File.WriteAllText(Path.Combine(outside, "keep"), "x");
        if (Link(Path.Combine(saves, "club.one", "slot7"), outside))
        {
            Same(true, Fails(() => Campaigns.DeleteSave("club.one", "slot7")).Contains("link"), "a link is left alone");
            Same(true, File.Exists(Path.Combine(outside, "keep")), "and what it points at");
            Directory.Delete(Path.Combine(saves, "club.one", "slot7"));
        }
        Campaigns.DeleteSave("club.one", "slot2");
        Same("slot1", string.Join(",", Campaigns.Slots("club.one").Select(s => s.Name)), "deleted");
        Same("", GameSettings.Load().LastCampaign, "no longer the last");
        Campaigns.DeleteSave("gone", "slot2");
        Same(false, Directory.Exists(Path.Combine(saves, "gone")), "its folder goes with the last");

        // the disc's own career, and a last career whose mod is off
        Campaigns.Play("club.one", "slot1").GetAwaiter().GetResult();
        Idle();
        Mods.Set("club.one", false);
        var had = Boots.Length;
        Same(true, Fails(() => Game.Launch()).Contains("isn't installed"), "its mod is off");
        Same(had, Boots.Length, "nothing started");
        Mods.Set("club.one", true);
        Campaigns.Play(null, null).GetAwaiter().GetResult();
        Same("||", Boots[^1], "Original GT Mode");
        Same("", GameSettings.Load().LastCampaign, "and Play goes there again");
        Idle();

        // the editor's test
        var temp = Directory.CreateTempSubdirectory("gt4campaigntest").FullName;
        var away = Path.Combine(Path.GetPathRoot(temp)!, "gt4-no-such-folder");
        Same(true, Fails(() => Campaigns.Test("club.one", away)).Contains("temporary"), "only a temporary folder");
        Same(true, Fails(() => Campaigns.Test("../x", temp)).Length > 0, "not an ID");
        helper = Pid(Ask("view"));
        var ended = new ManualResetEventSlim();
        Campaigns.Test("club.one", temp, ended.Set).GetAwaiter().GetResult();
        Same($"club.one|{Platform.WinePath(temp)}|1", Boots[^1], "the test career");
        Same(helper, Pid(Ask("launched")), "the editor's helper stays");
        Same("", GameSettings.Load().LastCampaign, "the test isn't the last career");
        Same(true, ended.Wait(TimeSpan.FromSeconds(20)), "told when it ends");
        Same(false, Directory.Exists(temp), "and its save is gone");
    }

    static void Removing()
    {
        Same(true, Mod("club.one").About.EndsWith("1 saved game of it: kept if the mod is removed."), "the details say what stays");
        Same(true, Mods.Remove("club.one")?.Contains("are kept"), "removing says so");
        Same("slot1", string.Join(",", Campaigns.Slots("club.one").Select(s => s.Name)), "and they are");
        Same(null, Mods.Remove("broken"), "nothing to say of one without saves");
    }

    // the stand-in game closes by itself
    static void Idle()
    {
        for (int i = 0; i < 100 && Game.Running; i++) Thread.Sleep(200);
    }

    static bool Link(string at, string to)
    {
        try { Directory.CreateSymbolicLink(at, to); return true; }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
        if (!OperatingSystem.IsWindows()) return false;
        using var p = Process.Start(new ProcessStartInfo("cmd", ["/c", "mklink", "/J", at, to]) { RedirectStandardOutput = true, RedirectStandardError = true })!;
        p.WaitForExit();
        return p.ExitCode == 0;
    }
}
