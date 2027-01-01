using System.Diagnostics;
using System.Text;
using System.Text.Json;

namespace GT4Launcher;

/// <summary>
/// The launcher's garage is the game's own: career figures (credits, days, date, completion, A-spec, B-spec, car count,
/// driver's garage name, riding car, weekly sales) are read straight from the save file in a few milliseconds
/// (SaveInfo.cs), and a stripped-down hidden GT4 run (GT4_GARAGE=1, GT4_GARAGE_OUT, src/hal/garage_snap.cpp) boots
/// directly into Home with a copy of the player's memory card, snaps the car bay straight from the render target,
/// writes garage.png + garage.json, and exits. Whatever the game would show (a tuned car, another colour, a mod's car)
/// is shown.
///
/// The copy is made before the game starts and thrown away after: the real card is never opened. What came of it is
/// kept in launcher_cache beside gt4pc.exe, one garage a card, and made again when the save has changed.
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

    // Home needs the same models and paints as the game. Spec II adds paints even to some disc cars.
    static string Added()
    {
        try { return string.Join('\n', File.ReadLines(Paths.SettingsFile).Select(l => l.Trim()).Where(l => l.Split('=')[0].Trim() is "vspec" or "specii_image" or "evo_off" or "evo_on" or ['r', 'y', 'g', 'a', 'r', ..])); }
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

    /// <summary>Merges instant direct-save figures with cached picture metadata (power, weight, engine, colour).</summary>
    static Dictionary<string, string>? MergeWords(Kept? kept, string stamp, Dictionary<string, string>? live)
    {
        if (live is null) return kept?.Words;
        var merged = new Dictionary<string, string>(StringComparer.Ordinal);
        if (kept?.Words is { } cached)
        {
            bool sameCar = kept.Stamp == stamp
                || (cached.TryGetValue("car", out var cc) && live.TryGetValue("car", out var lc) && cc == lc);
            if (sameCar)
                foreach (var (k, v) in cached)
                    if (v.Length > 0) merged[k] = v;
        }
        foreach (var (k, v) in live)
            if (v.Length > 0) merged[k] = v;
        return merged.Count > 0 ? merged : null;
    }

    /// <summary>What there is to show for the card played: its picture and figures if they have been made (current: from
    /// the save as it is now). Career figures are read straight from the save so they appear immediately.</summary>
    public static object State()
    {
        var card = Saves.ActiveName;
        var stamp = Stamp(card);
        var name = stamp.Length == 0 ? "" : Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(Encoding.UTF8.GetBytes(card.ToLowerInvariant())))[..16];
        var kept = name.Length > 0 ? Load(name) : null;
        Dictionary<string, string>? live = null;
        if (name.Length > 0)
        {
            var s = GameSettings.Load();
            live = SaveInfo.Read(Path.Combine(Saves.Root, card), s.Vspec, s.EvoOff);
        }
        string Url(string file) => $"{file}?v={File.GetLastWriteTimeUtc(Path.Combine(Cache, file)).Ticks}";
        return new
        {
            card,
            save = name.Length > 0,
            lastSaved = name.Length > 0 ? File.GetLastWriteTime(Path.Combine(Saves.Root, card, Saves.Gt4Save, Saves.Gt4Save)) : (DateTime?)null,
            picture = kept is null ? null : Url($"garage/{name}.png"),
            empty = File.Exists(Path.Combine(Dir, "empty.png")) ? Url("garage/empty.png") : null,
            words = MergeWords(kept, stamp, live),
            current = name.Length > 0 ? kept is not null && kept.Stamp == stamp : File.Exists(Path.Combine(Dir, "empty.png")),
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
            // Stripped-down settings for fast garage snap: no race HUD art (sharp_ui = false), no steering wheel / FFB
            // (wheel = off), no PSO precompile or shader cache writes (GT4_GARAGE=1), Z-tune's lines over the car invisible.
            File.WriteAllText(Path.Combine(dir, "gt4.ini"), string.Join('\n',
                "settings_version = 4", "profile = enhanced", "sharp_ui = false", "wheel = off",
                $"width = {W}", $"height = {H}", "fullscreen = false", "aspect = 16:9", "vsync = false", "max_fps = 0",
                "discord_status = false", "telemetry = false", $"disc = {Platform.WinePath(disc)}", Added(), ""));
            var outPng = Path.Combine(dir, "garage.png");
            var outJson = Path.Combine(dir, "garage.json");
            var env = new Dictionary<string, string>
            {
                ["GT4_HIDDEN"] = "1",
                ["GT4_GARAGE"] = "1",
                ["GT4_GARAGE_OUT"] = Platform.WinePath(dir),
                ["GT4_PARENT_PID"] = Environment.ProcessId.ToString(),
                ["GT4_AUDIO"] = "0",
                ["GT4_SPEED"] = "8",
                ["GT4_MOVIE_CUT"] = "1",
                ["GT4_PSO_PRECOMPILE"] = "0",
                ["GT4_BOOT_SCREEN"] = "0",
                ["GT4_RESOLUTION"] = $"{W}x{H}",
                ["GT4_FULLSCREEN"] = "0",
                ["GT4_INI"] = Platform.WinePath(Path.Combine(dir, "gt4.ini")),
                ["GT4_MEMCARD"] = Platform.WinePath(Path.Combine(dir, "card")),
                ["GT4_LOG_DIR"] = Platform.WinePath(dir),
            };
            if (Environment.GetEnvironmentVariable("GT4_GARAGE_KEEP_FULL") is { Length: > 0 } full)
                env["GT4_GARAGE_KEEP_FULL"] = full;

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
            var words = await Start(async own =>
            {
                tell?.Invoke("Opening your garage");
                File.Delete(outPng);
                File.Delete(outJson);
                game = Process.Start(Game.Command(Paths.Exe, ["--boot", Platform.WinePath(disc), Mark], env))
                    ?? throw new InvalidOperationException("The game didn't start.");

                // Wait for gt4pc.exe to write garage.png + garage.json and exit.
                while (!game.HasExited)
                {
                    if (File.Exists(outJson) && File.Exists(outPng))
                    {
                        // Give the process a short moment to finish TerminateProcess(0) cleanly before cleanup.
                        using var settle = CancellationTokenSource.CreateLinkedTokenSource(own);
                        settle.CancelAfter(500);
                        try { await game.WaitForExitAsync(settle.Token); } catch (OperationCanceledException) when (!own.IsCancellationRequested) { }
                        break;
                    }
                    await Task.Delay(30, own);
                }

                if (!File.Exists(outPng) || !File.Exists(outJson))
                    throw new InvalidOperationException($"The garage snapshot didn't finish (exit {(game.HasExited ? game.ExitCode.ToString() : "running")}).");

                return JsonSerializer.Deserialize<Dictionary<string, string>>(File.ReadAllText(outJson))
                    ?? new Dictionary<string, string>();
            }, e => { LauncherLog.Note($"garage: started again ({e.GetType().Name}: {e.Message})"); End(); }, limit, stop);
            Directory.CreateDirectory(Dir);
            File.Move(outPng, Path.Combine(Dir, name + ".png"), true);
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
                foreach (var f in Directory.GetFiles(dir, "*.*").Where(f => Path.GetExtension(f) is ".png" or ".log" or ".json"))
                    try { File.Copy(f, Path.Combine(keep, Path.GetFileName(f)), true); } catch (IOException) { }
            try { if (game is { HasExited: false }) game.Kill(true); } catch { }
            Game.EndStray(Mark);
            game?.Dispose();
            for (int i = 0; i < 10 && Directory.Exists(dir); i++)
                try { Directory.Delete(dir, true); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { await Task.Delay(200, CancellationToken.None); }
        }
    }

    static void Copy(string from, string to)
    {
        foreach (var f in new DirectoryInfo(from).EnumerateFiles("*", SearchOption.AllDirectories))
        {
            var there = Path.Combine(to, Path.GetRelativePath(from, f.FullName));
            Directory.CreateDirectory(Path.GetDirectoryName(there)!);
            f.CopyTo(there, true);
        }
    }
}
