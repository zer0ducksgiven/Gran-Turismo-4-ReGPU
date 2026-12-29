using System.Diagnostics;
using System.Net.Sockets;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace GT4Launcher;

/// <summary>
/// The launcher's garage is the game's own: GT4 is started out of sight with a copy of the player's memory card, goes
/// to Home, and its garage, with the player's car in it, is photographed there and the page's figures are read off
/// it. The menus' little pictures (the garage door, the memory card, the Options page's) come from the same run. So
/// nothing of the game is shipped, and whatever the game would show (a tuned car, another colour, a mod's car) is
/// shown.
///
/// The copy is made before the game starts and thrown away after: the real card is never opened. What came of it is
/// kept in launcher_cache beside gt4pc.exe, one garage a card, and made again when the save has changed.
/// (src/host/automation.cpp: the control port the game is driven through. It listens on this computer only, and only
/// in runs started with GT4_CONTROL_PORT.)
/// </summary>
public static class Garage
{
    public static string Cache => Path.Combine(Paths.GameDir, "launcher_cache");
    static string Dir => Path.Combine(Cache, "garage");
    /// <summary>The run's argument, which the game itself doesn't know: a run that is no game of the player's (Game.Running).</summary>
    public const string Mark = "--garage";
    /// <summary>What the game leaves beside gt4pc.exe when the graphics driver hung or was reset (src/host/presenter.cpp, MarkHang).</summary>
    public const string HangMark = "gt4_gpu_hang";
    const int Version = 1; // of what is kept: another one makes it anew
    const int W = 2560, H = 1440;

    /// <summary>How long ago the graphics driver was reset under the game; null: not that anybody knows.</summary>
    internal static TimeSpan? SinceHang(string gameDir, DateTime utcNow)
    {
        try
        {
            var mark = new FileInfo(Path.Combine(gameDir, HangMark));
            return mark.Exists && utcNow - mark.LastWriteTimeUtc is var age && age >= TimeSpan.Zero ? age : null;
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException) { return null; }
    }
    /// <summary>A run started while the driver is being reset, or just after, can stand still for good. So then: a wait first (the
    /// reset takes about 5 s), and a limit for the way to GT4's Home page, which is there in 5 s as a rule. No limit at any other
    /// time: a slow PC's first start may take a minute.</summary>
    internal static (TimeSpan Wait, TimeSpan Limit) AfterHang(TimeSpan? since) =>
        since is not { } ago || ago > TimeSpan.FromMinutes(5) ? (TimeSpan.Zero, Timeout.InfiniteTimeSpan) :
        (ago < TimeSpan.FromSeconds(6) ? TimeSpan.FromSeconds(6) - ago : TimeSpan.Zero, TimeSpan.FromSeconds(20));

    /// <summary>With a limit: the start is tried a second time, with three times as long, when it fails or takes longer. ended clears up after the first.</summary>
    internal static async Task<T> Start<T>(Func<CancellationToken, Task<T>> start, Action<Exception> ended, TimeSpan limit, CancellationToken stop)
    {
        if (limit == Timeout.InfiniteTimeSpan) return await start(stop);
        for (int go = 1; ; go++)
        {
            using var own = CancellationTokenSource.CreateLinkedTokenSource(stop);
            var most = go == 1 ? limit : limit * 3;
            own.CancelAfter(most);
            try { return await start(own.Token); }
            catch (Exception e) when (!stop.IsCancellationRequested)
            {
                if (e is OperationCanceledException) e = new TimeoutException($"GT4 wasn't at its Home page within {most.TotalSeconds:0} s.");
                if (go == 2) throw e;
                ended(e);
            }
        }
    }

    public sealed record Kept(int Version, string Stamp, DateTime Made, Dictionary<string, string> Words);

    static readonly object Gate = new();
    static CancellationTokenSource? _stop;
    static Task? _run;
    /// <summary>When the run under way was started; null while there is none.</summary>
    public static DateTime? Since { get; private set; }

    // the save's files with their times: another one, or one the game has written since, has another garage
    static string Stamp(string card)
    {
        var dir = Path.Combine(Saves.Root, card, Saves.Gt4Save);
        return !File.Exists(Path.Combine(dir, Saves.Gt4Save)) ? "" : string.Join('|',
            new DirectoryInfo(dir).EnumerateFiles().OrderBy(f => f.Name, StringComparer.Ordinal).Select(f => $"{f.Name}:{f.Length}:{f.LastWriteTimeUtc.Ticks}").Append(Added()));
    }

    // the player's settings that change what Home says: Z-tune and Rygar Edition with their features
    static string Added()
    {
        try { return string.Join('\n', File.ReadLines(Paths.SettingsFile).Select(l => l.Trim()).Where(l => l.Split('=')[0].Trim() is "vspec" or "evo_off" or "evo_on" or ['r', 'y', 'g', 'a', 'r', ..])); }
        catch (IOException) { return ""; }
    }

    static string Name(string card) => Stamp(card).Length == 0 ? "" : Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(Encoding.UTF8.GetBytes(card.ToLowerInvariant())))[..16];

    static Kept? Load(string name)
    {
        try
        {
            var file = Path.Combine(Dir, name + ".json");
            return File.Exists(file) && File.Exists(Path.Combine(Dir, name + ".png")) && JsonSerializer.Deserialize<Kept>(File.ReadAllText(file)) is { Version: Version } k ? k : null;
        }
        catch (Exception e) when (e is IOException or JsonException or UnauthorizedAccessException) { return null; }
    }

    /// <summary>What there is to show for the card played: its picture and figures if they have been made (current: from
    /// the save as it is now).</summary>
    public static object State()
    {
        var card = Saves.ActiveName;
        var name = Name(card);
        var kept = name.Length > 0 ? Load(name) : null;
        string Url(string file) => $"{file}?v={File.GetLastWriteTimeUtc(Path.Combine(Cache, file)).Ticks}";
        return new
        {
            card,
            save = name.Length > 0,
            lastSaved = name.Length > 0 ? File.GetLastWriteTime(Path.Combine(Saves.Root, card, Saves.Gt4Save, Saves.Gt4Save)) : (DateTime?)null,
            picture = kept is null ? null : Url($"garage/{name}.png"),
            empty = File.Exists(Path.Combine(Dir, "empty.png")) ? Url("garage/empty.png") : null,
            words = kept?.Words,
            current = name.Length > 0 ? kept is not null && kept.Stamp == Stamp(card) : File.Exists(Path.Combine(Dir, "empty.png")),
            making = Since is not null,
        };
    }

    /// <summary>Makes the garage of the card played, unless it is there already. One at a time; false: nothing to do or
    /// stopped by Stop (the player started the game).</summary>
    public static async Task<bool> Make(Action<string>? tell = null)
    {
        Task? before;
        lock (Gate) before = _run;
        if (before is not null) try { await before; } catch { }
        var card = Saves.ActiveName;
        var name = Name(card);
        bool fresh = name.Length == 0; // no career yet: the empty garage, on a new card that is thrown away
        if (fresh ? File.Exists(Path.Combine(Dir, "empty.png")) : Load(name)?.Stamp == Stamp(card)) return false;
        var disc = GameSettings.Load().Disc;
        if (!File.Exists(Paths.Exe) || !File.Exists(disc) || Game.Running) return false;
        if (Platform.Linux && ShaderCompiler.Problem(Paths.Exe) is not null) return false;
        var stop = new CancellationTokenSource(TimeSpan.FromMinutes(3));
        Task run;
        lock (Gate)
        {
            if (_run is { IsCompleted: false }) return false;
            _stop = stop;
            Since = DateTime.Now.AddSeconds(-1);
            _run = run = Task.Run(() => Run(card, fresh ? "empty" : name, fresh, disc, stop.Token, tell));
        }
        try { await run; return true; }
        catch (OperationCanceledException) { return false; }
        finally { lock (Gate) { Since = null; _run = null; } }
    }

    /// <summary>Ends a run under way: the player's own game goes first.</summary>
    public static async Task Stop()
    {
        Task? run;
        lock (Gate) { run = _run; _stop?.Cancel(); }
        if (run is not null) try { await run; } catch { }
    }

    static async Task Run(string card, string name, bool fresh, string disc, CancellationToken stop, Action<string>? tell)
    {
        var dir = Path.Combine(Path.GetTempPath(), "gt4_garage_" + Guid.NewGuid().ToString("N")[..8]);
        Directory.CreateDirectory(Path.Combine(dir, "card"));
        Process? game = null;
        try
        {
            var stamp = Stamp(card);
            if (!fresh) Copy(Path.Combine(Saves.Root, card), Path.Combine(dir, "card"));
            // GT4 with what the player has added to it, at the size the pieces are cut from; Z-tune's lines over the car
            // are written but not seen (GT4_GARAGE)
            File.WriteAllText(Path.Combine(dir, "gt4.ini"), string.Join('\n', "settings_version = 4", "profile = enhanced", $"width = {W}", $"height = {H}", "fullscreen = false",
                "aspect = 16:9", "vsync = false", "max_fps = 0", "discord_status = false", "telemetry = false", $"disc = {Platform.WinePath(disc)}", Added(), ""));
            var port = Path.Combine(dir, "port.txt");
            var env = new Dictionary<string, string>
            {
                ["GT4_HIDDEN"] = "1", ["GT4_GARAGE"] = "1", ["GT4_AUDIO"] = "0", ["GT4_SPEED"] = "8", ["GT4_MOVIE_CUT"] = "1",
                ["GT4_RESOLUTION"] = $"{W}x{H}", ["GT4_FULLSCREEN"] = "0", ["GT4_CONTROL_PORT"] = "0", ["GT4_CONTROL_PORT_FILE"] = Platform.WinePath(port),
                ["GT4_INI"] = Platform.WinePath(Path.Combine(dir, "gt4.ini")), ["GT4_MEMCARD"] = Platform.WinePath(Path.Combine(dir, "card")), ["GT4_LOG_DIR"] = Platform.WinePath(dir),
            };
            LauncherLog.Note($"garage: {(fresh ? "an empty one" : card)}");
            var (wait, limit) = AfterHang(SinceHang(Paths.GameDir, DateTime.UtcNow));
            if (wait > TimeSpan.Zero)
            {
                LauncherLog.Note($"garage: the graphics driver was reset, {wait.TotalSeconds:0.0} s for it to come back");
                tell?.Invoke("Waiting for the graphics driver");
                await Task.Delay(wait, stop);
            }
            void End()
            {
                try { if (game is { HasExited: false }) game.Kill(true); } catch { }
                Game.EndStray(Mark);
                game?.Dispose();
                game = null;
            }
            using var c = await Start(async own =>
            {
                tell?.Invoke("Starting GT4");
                File.Delete(port);
                game = Process.Start(Game.Command(Paths.Exe, ["--boot", Platform.WinePath(disc), Mark], env)) ?? throw new InvalidOperationException("The game didn't start.");
                int at = 0;
                while (!File.Exists(port) || !int.TryParse(Read(port).Trim(), out at))
                {
                    if (game.HasExited && !Platform.Linux) throw new InvalidOperationException("The game closed.");
                    await Task.Delay(100, own);
                }
                var there = new Control(at);
                try { await Home(there, fresh, own, tell); }
                catch { there.Dispose(); throw; }
                return there;
            }, e => { LauncherLog.Note($"garage: started again ({e.GetType().Name}: {e.Message})"); End(); }, limit, stop);
            tell?.Invoke("Taking its picture");
            await c.Ask(stop, "set_speed", ("speed", 1));
            // what is drawn can be seconds behind the game (the first start makes the shaders too), so each picture is
            // waited for until it is the page it should be
            Picture first = await c.Shot(Path.Combine(dir, "a.png"), IsHome, stop);
            var home = await c.Ui(stop);
            File.WriteAllText(Path.Combine(dir, "home.log"), home.ToJsonString()); // (kept with the pictures: GT4_GARAGE_KEEP)
            var words = Figures(first, home);
            Directory.CreateDirectory(Dir);
            Cut(first, 112, 484, 1043, 394).Write(Path.Combine(dir, "garage.png"));
            await c.Ask(stop, "set_speed", ("speed", 8));
            if (words.TryGetValue("car", out var mine)) // how many there are, and GT4's own word on the power
            {
                await c.Focus("Garage", stop);
                await c.Press("cross", 1, stop);
                await c.Until(ui => c.Page(ui) == "GarageRoot" && Said(ui).Any(w => w.Name == "cars"), 30, stop);
                var list = Said(await c.Ui(stop));
                words["cars"] = list.First(w => w.Name == "cars").Text.Split(' ')[0].Split('/')[^1];
                for (int i = 0; i + 2 < list.Count && !words.ContainsKey("power"); i++)
                    if (list[i].Name == "name" && list[i + 1].Name == "year" && list[i + 2].Name == "item0" && mine.EndsWith(list[i + 1].Text) && mine.StartsWith(list[i].Text.TrimEnd('.', ' '), StringComparison.Ordinal))
                        words["power"] = list[i + 2].Text;
                await c.Press("triangle", 1, stop);
                await c.Until(ui => c.Page(ui) == "HomeRoot" && c.Focused(ui) == "Garage", 30, stop);
            }
            File.Move(Path.Combine(dir, "garage.png"), Path.Combine(Dir, name + ".png"), true);
            File.WriteAllText(Path.Combine(Dir, name + ".json"), JsonSerializer.Serialize(new Kept(Version, stamp, DateTime.Now, words)));
            LauncherLog.Note("garage: done");
        }
        catch (Exception e)
        {
            LauncherLog.Note($"garage: {e.GetType().Name}: {e.Message}");
            throw;
        }
        finally
        {
            if (Environment.GetEnvironmentVariable("GT4_GARAGE_KEEP") is { Length: > 0 } keep)
                foreach (var f in Directory.GetFiles(dir, "*.*").Where(f => Path.GetExtension(f) is ".png" or ".log")) File.Copy(f, Path.Combine(keep, Path.GetFileName(f)), true);
            try { if (game is { HasExited: false }) game.Kill(true); } catch { }
            Game.EndStray(Mark);
            game?.Dispose();
            for (int i = 0; i < 10 && Directory.Exists(dir); i++)
                try { Directory.Delete(dir, true); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { await Task.Delay(200, CancellationToken.None); }
        }
    }

    // the game's pages, told by their colours at a few places
    static (double R, double G, double B) At(Picture p, int x, int y, int w, int h) => Cut(p, x, y, w, h).Mean;
    static bool Whole(Picture p) => p.Height * 1920 / p.Width >= 1079; // (the first ones have half their lines)
    static bool Red(Picture p, int x, int y, int w, int h) => At(p, x, y, w, h) is var m && m.R > m.B + 15;
    static bool Dark(Picture p, int x, int y, int w, int h) => At(p, x, y, w, h).G < 40;
    // Home: the red of its head, and the garage's door as high as it goes
    static bool IsHome(Picture p) => Whole(p) && Red(p, 20, 10, 30, 60) && Dark(p, 20, 1000, 300, 60) && !Dark(p, 120, 195, 60, 20) && Dark(p, 300, 493, 200, 8);

    static List<(string Name, string Text, long Of)> Said(JsonNode ui) =>
        [.. ui["words"]!.AsArray().Select(w => (w!["name"]?.GetValue<string>() ?? "", w["words"]?.GetValue<string>().Trim() ?? "", w["parent"]?.GetValue<long>() ?? 0))];

    /// <summary>What Home says of the career, by what it is: its figures are pairs of a label and a value.</summary>
    static Dictionary<string, string> Figures(Picture home, JsonNode ui)
    {
        var said = Said(ui);
        string Named(string name) => said.FirstOrDefault(w => w.Name == name).Text ?? "";
        string Beside(string label) => said.FirstOrDefault(w => w.Text == label && w.Name == "label") is { Of: not 0 } l ? said.FirstOrDefault(w => w.Name == "value" && w.Of == l.Of).Text ?? "" : "";
        var o = new Dictionary<string, string>
        {
            ["complete"] = Beside("Complete").Replace("%%", " %"), ["aspec"] = Beside("A-spec Points").Split(' ')[0], ["bspec"] = Beside("B-spec Skill Level"), ["days"] = Beside("Days").Split(' ')[0],
            ["car"] = Named("CarName").Replace('`', '\''), ["date"] = $"{Named("day")} {Named("month")}".Trim(),
            ["garage"] = said.LastOrDefault(w => w.Name == "label" && w.Text.EndsWith("'s Home", StringComparison.Ordinal)).Text?.Replace("'s Home", "'s Garage") ?? "",
            ["sale"] = Named("Sale").Replace("Sale this week:", "").Replace(" and ", ", ").Trim(),
            ["money"] = said.LastOrDefault(w => w.Name == "label" && w.Text.Length > 0 && w.Text.All(ch => char.IsAsciiDigit(ch) || ch == ',')).Text ?? "",
        };
        if (Named("CarSpec").Split("   ", StringSplitOptions.TrimEntries | StringSplitOptions.RemoveEmptyEntries) is [var power, var weight, ..] spec) (o["power"], o["weight"], o["engine"]) = (power, weight, spec.Length > 2 ? spec[2] : "");
        // the little square before the car's name in the head, which moves with the name (the widgets' places are of 640 x 480)
        if (o["car"].Length > 0 && ui["widgets"]!.AsArray().FirstOrDefault(w => w!["text"]?.GetValue<string>() == "chip")?["x"]?.GetValue<double>() is { } at)
        {
            var (r, g, b) = At(home, (int)(at * 3) + 8, 60, 14, 20);
            o["colour"] = $"#{(int)r:x2}{(int)g:x2}{(int)b:x2}";
        }
        return o.Where(w => w.Value.Length > 0).ToDictionary();
    }

    static Picture Cut(Picture p, int x, int y, int w, int h)
    {
        double k = p.Width / 1920.0;
        return p.Cut((int)Math.Round(x * k), (int)Math.Round(y * k), (int)Math.Round(w * k), (int)Math.Round(h * k));
    }

    static string Read(string file) { try { return File.ReadAllText(file); } catch (IOException) { return ""; } }

    static void Copy(string from, string to)
    {
        foreach (var f in new DirectoryInfo(from).EnumerateFiles("*", SearchOption.AllDirectories))
        {
            var there = Path.Combine(to, Path.GetRelativePath(from, f.FullName));
            Directory.CreateDirectory(Path.GetDirectoryName(there)!);
            f.CopyTo(there, true);
        }
    }

    /// <summary>From the start of the game to Home, as a player would: past the films and the title screen; without a
    /// save through making one, and a name for the driver.</summary>
    static async Task Home(Control c, bool fresh, CancellationToken stop, Action<string>? tell)
    {
        bool typed = Environment.GetEnvironmentVariable("GT4_GARAGE_LOST") == "1"; // (the test's: as if the first letter had been lost)
        while (true)
        {
            var ui = await c.Ui(stop);
            var (page, on) = (c.Page(ui), c.Focused(ui));
            if (page == "HomeRoot" && on is "Garage" or "Option" or "Save" or "Status") return;
            if (c.Has(ui, "BeginnerHall") && c.Has(ui, "Home")) // GT Mode's map
            {
                tell?.Invoke("Driving home");
                await c.Focus("Home", stop);
                await c.Press("cross", 2, stop);
            }
            else if (page is "MovieRoot" or "LoadRoot" && on == "MovieRoot") await c.Press("cross", .5, stop);
            else if (on is "Arcade" or "GTmode" or "ReplayTheater")
            {
                tell?.Invoke("Opening GT Mode");
                if (on != "GTmode") await c.Focus("GTmode", stop);
                await c.Press("cross", 1.5, stop);
            }
            else if (fresh && (page == "EntryRoot" || on?.StartsWith("key_") == true))
            {
                if (!typed) { if (on == "key_enter") await c.Press("left", .3, stop); else { await c.Press("cross", .3, stop); typed = true; } }
                else if (on != "key_enter") await c.Press("right", .3, stop);
                else { await c.Press("cross", 1.5, stop); typed = false; } // (still here after that: the letter was pressed too early to count, and an empty name isn't taken)
            }
            else if (on is "Yes" or "OK") await c.Press("cross", 1.2, stop);
            else await c.Wait(.4, stop);
        }
    }

    /// <summary>The game's control port: a line of JSON there and one back.</summary>
    sealed class Control : IDisposable
    {
        readonly TcpClient _tcp = new() { NoDelay = true };
        readonly StreamReader _in;
        readonly Stream _out;
        int _id;

        public Control(int port)
        {
            _tcp.Connect(System.Net.IPAddress.Loopback, port);
            _out = _tcp.GetStream();
            _in = new StreamReader(_out, Encoding.UTF8);
        }

        public async Task<JsonNode> Ask(CancellationToken stop, string cmd, params (string Key, JsonNode? Value)[] args)
        {
            var o = new JsonObject { ["id"] = ++_id, ["cmd"] = cmd };
            foreach (var (k, v) in args) o[k] = v;
            await _out.WriteAsync(Encoding.UTF8.GetBytes(o.ToJsonString() + "\n"), stop);
            var r = JsonNode.Parse(await _in.ReadLineAsync(stop) ?? throw new IOException("The game closed.")) ?? throw new IOException("The game gave no answer.");
            return r["ok"]?.GetValue<bool>() == true ? r : throw new InvalidOperationException(r["error"]?.GetValue<string>() ?? $"{cmd} failed.");
        }

        public Task<JsonNode> Ui(CancellationToken stop) => Ask(stop, "get_ui_state");
        public string Page(JsonNode ui) => ui["last_page"]?.GetValue<string>() ?? "";
        static IEnumerable<JsonNode> Widgets(JsonNode ui) => ui["widgets"]!.AsArray().Where(w => w?["visible"]?.GetValue<bool>() == true && w["text"] is not null)!;
        public string? Focused(JsonNode ui) => Widgets(ui).LastOrDefault(w => w["focused"]?.GetValue<bool>() == true)?["text"]?.GetValue<string>();
        public bool Has(JsonNode ui, string name) => Widgets(ui).Any(w => w["text"]!.GetValue<string>() == name);

        /// <summary>Lets the game's own clock run on.</summary>
        public async Task Wait(double seconds, CancellationToken stop)
        {
            async Task<double> Now() => (await Ask(stop, "status"))["game_seconds"]!.GetValue<double>();
            var until = await Now() + seconds;
            for (int i = 0; i < 200 && await Now() < until; i++) await Task.Delay(30, stop);
        }

        public async Task Press(string button, double after, CancellationToken stop)
        {
            await Ask(stop, "tap", ("button", button), ("duration", 0.08), ("wait", true));
            await Wait(after, stop);
        }

        public async Task Until(Func<JsonNode, bool> there, double seconds, CancellationToken stop)
        {
            for (var end = DateTime.Now.AddSeconds(seconds); !there(await Ui(stop)); await Task.Delay(50, stop))
                if (DateTime.Now > end) throw new TimeoutException("The game didn't get to the page expected.");
        }

        /// <summary>Moves the pointer to a thing on the page, with the direction buttons.</summary>
        public async Task Focus(string name, CancellationToken stop)
        {
            for (int i = 0; i < 30; i++)
            {
                var ui = await Ui(stop);
                var to = Widgets(ui).FirstOrDefault(w => w["text"]!.GetValue<string>() == name);
                var from = Widgets(ui).LastOrDefault(w => w["focused"]?.GetValue<bool>() == true);
                if (to is null || from is null) { await Wait(.3, stop); continue; }
                if (from["text"]!.GetValue<string>() == name) return;
                double Mid(JsonNode w, string at, string size) => w[at]!.GetValue<double>() + w[size]!.GetValue<double>() / 2;
                double dx = Mid(to, "x", "w") - Mid(from, "x", "w"), dy = Mid(to, "y", "h") - Mid(from, "y", "h");
                await Press(Math.Abs(dx) >= Math.Abs(dy) ? dx > 0 ? "right" : "left" : dy > 0 ? "down" : "up", .35, stop);
            }
            throw new TimeoutException($"{name} isn't on the game's page.");
        }

        /// <summary>The first picture that is the page wanted, and one more after it, when the page stands still.</summary>
        public async Task<Picture> Shot(string file, Func<Picture, bool> wanted, CancellationToken stop)
        {
            bool before = false;
            for (var end = DateTime.Now.AddSeconds(90); ; await Task.Delay(200, stop))
            {
                await Ask(stop, "screenshot", ("path", Platform.WinePath(file)), ("include_data", false));
                var p = Picture.Read(file);
                bool now = wanted(p);
                if (now && before) return p;
                before = now;
                if (DateTime.Now > end) throw new TimeoutException($"The game's picture didn't become the page expected ({Path.GetFileName(file)}).");
            }
        }

        public void Dispose() => _tcp.Dispose();
    }
}
