using System.Diagnostics;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading.Channels;

namespace GT4Launcher;

/// <summary>
/// Campaigns. Their rules are the game's (src/hal/campaign): the launcher keeps one helper running, gt4pc.exe
/// --campaign-editor, and passes it the page's requests, one JSON object a line each way. Here is only what needs no
/// rules: that process, the campaigns' saved games (campaign_saves beside gt4pc.exe, never in memcard) and the
/// start of a campaign.
/// </summary>
public static class Campaigns
{
    /// <summary>The helper's argument (Game.Running leaves such a run out: it is no game).</summary>
    public const string HelperArg = "--campaign-editor";
    public static string SaveRoot => Path.Combine(Paths.GameDir, "campaign_saves");

    // ---- the helper

    sealed class Helper
    {
        public required Process Process;
        public required StreamWriter Input;
        public required string Key;
        public required Channel<string> Lines;
        /// <summary>The page has a view of this one: the rows it names are its own.</summary>
        public bool Shown;
        public bool Answered;

        public void End()
        {
            // at the end of its input it ends by itself
            try { Input.Close(); } catch { }
            try { if (!Process.WaitForExit(500)) Process.Kill(entireProcessTree: true); } catch { }
            Game.EndStray(HelperArg);
            try { Process.WaitForExit(2000); } catch { } // (gt4pc.exe is free to replace only once it is gone)
            Process.Dispose();
            Lines.Writer.TryComplete(); // whoever waits for a line hears at once
        }
    }

    static readonly SemaphoreSlim Turn = new(1, 1);
    static readonly object Gate = new();
    static Helper? _helper;
    static int _id, _held;

    // (the first answer waits for the program to start, through Proton, and read the disc)
    internal static TimeSpan FirstWait = TimeSpan.FromSeconds(60), Wait = TimeSpan.FromSeconds(30);

    /// <summary>Ends the helper: before a game starts, before the mods or the game's files change, and as the launcher
    /// closes. A request it is working on fails; the next one starts another.</summary>
    public static void Stop()
    {
        Helper? h;
        lock (Gate) (h, _helper) = (_helper, null);
        h?.End();
    }

    /// <summary>Stop, and no new one until this is disposed: while an update replaces gt4pc.exe.</summary>
    public static IDisposable Hold()
    {
        lock (Gate) _held++;
        Stop();
        return new Held();
    }

    sealed class Held : IDisposable
    {
        bool _gone;
        public void Dispose()
        {
            lock (Gate) if (!_gone) { _gone = true; _held--; }
        }
    }

    /// <summary>The running helper, or a new one: there is none yet, it has ended, or the disc or the game is another.</summary>
    static Helper Ensure()
    {
        var disc = GameSettings.Load().Disc;
        if (!File.Exists(Paths.Exe)) throw new InvalidOperationException($"{Paths.ExeName} is missing from this install.");
        if (!File.Exists(disc)) throw new InvalidOperationException("Pick your Gran Turismo 4 disc image first (Options, Disc).");
        var key = string.Join('|', disc, File.GetLastWriteTimeUtc(disc).Ticks, File.GetLastWriteTimeUtc(Paths.Exe).Ticks);
        Helper? old;
        lock (Gate)
        {
            if (_helper is { } now && now.Key == key && !now.Process.HasExited) return now;
            (old, _helper) = (_helper, null);
        }
        old?.End();
        lock (Gate)
        {
            if (_held > 0) throw new InvalidOperationException("The game is being updated: try again in a moment.");
            Directory.CreateDirectory(Paths.Mods);
            var logs = Path.Combine(Path.GetTempPath(), "gt4pc-campaigns");
            Directory.CreateDirectory(logs);
            var psi = Game.Command(Paths.Exe, [HelperArg, Platform.WinePath(disc), Platform.WinePath(Paths.Mods)],
                new() { ["GT4_LOG_DIR"] = Platform.WinePath(logs) }, // the player's gt4.log stays as it was
                output: null, input: true);
            psi.RedirectStandardInput = psi.RedirectStandardOutput = psi.RedirectStandardError = true;
            psi.StandardInputEncoding = new UTF8Encoding(false);
            psi.StandardOutputEncoding = psi.StandardErrorEncoding = Encoding.UTF8;
            var p = Process.Start(psi) ?? throw new InvalidOperationException($"{Paths.ExeName} didn't start.");
            var lines = Channel.CreateUnbounded<string>();
            p.OutputDataReceived += (_, e) => { if (e.Data is null) lines.Writer.TryComplete(); else lines.Writer.TryWrite(e.Data); };
            p.ErrorDataReceived += (_, _) => { }; // read, or a chatty one would stand still on a full pipe
            p.BeginOutputReadLine();
            p.BeginErrorReadLine();
            LauncherLog.Note($"campaigns: helper started, pid {p.Id}");
            return _helper = new Helper { Process = p, Input = p.StandardInput, Key = key, Lines = lines };
        }
    }

    static void Drop(Helper h)
    {
        lock (Gate)
        {
            if (_helper != h) return; // (Stop has it)
            _helper = null;
        }
        h.End();
    }

    /// <summary>These need no page of the helper's: every other command names something on one.</summary>
    static readonly HashSet<string> Pageless = ["view", "campaigns", "reload", "quit"];

    /// <summary>One request to the helper and its reply, without its "id" and "ok". A refusal is thrown. A command for a
    /// page of a helper that is gone is not sent: the new one's page comes back, marked "restarted".</summary>
    public static async Task<JsonObject> Ask(JsonObject request)
    {
        await Turn.WaitAsync();
        try
        {
            var h = Ensure();
            var cmd = request["cmd"]?.GetValue<string>() ?? "";
            bool restarted = !h.Shown && !Pageless.Contains(cmd);
            var send = restarted ? new JsonObject { ["cmd"] = "view" } : (JsonObject)request.DeepClone();
            int id = ++_id;
            send["id"] = id;
            using var time = new CancellationTokenSource(h.Answered && cmd != "reload" ? Wait : FirstWait);
            try
            {
                await h.Input.WriteAsync((send.ToJsonString() + "\n").AsMemory(), time.Token);
                await h.Input.FlushAsync(time.Token);
                while (true)
                {
                    var line = await h.Lines.Reader.ReadAsync(time.Token);
                    if (!line.StartsWith('{')) continue;
                    JsonObject? reply;
                    try { reply = JsonNode.Parse(line) as JsonObject; } catch (JsonException) { continue; }
                    if (reply?["id"] is not JsonValue n || !n.TryGetValue(out int of) || of != id) continue;
                    h.Answered = true;
                    bool ok = reply["ok"]?.GetValue<bool>() == true;
                    reply.Remove("id");
                    reply.Remove("ok");
                    if (!ok) throw new InvalidOperationException(reply["error"]?.GetValue<string>() ?? "The campaign editor couldn't do that.");
                    if (reply["view"] is not null) h.Shown = true;
                    if (restarted) reply["restarted"] = true;
                    return reply;
                }
            }
            catch (OperationCanceledException)
            {
                LauncherLog.Note($"campaigns: no answer to {cmd}");
                Drop(h);
                throw new InvalidOperationException("The campaign editor didn't answer. Try again.");
            }
            catch (Exception e) when (e is ChannelClosedException or IOException or ObjectDisposedException)
            {
                LauncherLog.Note($"campaigns: the helper ended during {cmd} ({e.GetType().Name})");
                Drop(h);
                throw new InvalidOperationException("The campaign editor stopped. Try again. If it keeps happening, send a report from Report a bug.");
            }
        }
        finally { Turn.Release(); }
    }

    // ---- ids, folders

    /// <summary>A campaign's ID (the game's rule): 1 to 96 of a-z 0-9 _ - . with no dot first, last or twice.</summary>
    public static bool ValidId(string? id) => id is { Length: > 0 and <= 96 } && id[0] != '.' && id[^1] != '.' && !id.Contains("..")
        && id.All(c => c is >= 'a' and <= 'z' or >= '0' and <= '9' or '_' or '-' or '.');

    public static bool ValidSlot(string? slot) => slot is { Length: > 4 and <= 8 } && slot.StartsWith("slot", StringComparison.Ordinal)
        && slot[4] != '0' && slot[4..].All(char.IsAsciiDigit);

    /// <summary>The disc's part of a save's path: its serial (SCUS-97328, the only disc the game takes).</summary>
    static string DiscKey => DiscSound.Identify(GameSettings.Load().Disc) is { } d && d.Serial.Length > 0
        ? d.Serial.Replace('_', '-').Replace(".", "") : "SCUS-97328";

    static string IdFolder(string id) => ValidId(id) ? Path.Combine(SaveRoot, DiscKey, id) : throw new ArgumentException("That isn't a campaign's ID.");
    public static string SlotFolder(string id, string slot) => ValidSlot(slot) ? Path.Combine(IdFolder(id), slot) : throw new ArgumentException("No such saved game.");

    public sealed record Slot(string Name, DateTime? LastSaved, long Bytes, bool Saved);

    /// <summary>A campaign's saved games on disk, by number. A folder with nothing in it is none.</summary>
    public static List<Slot> Slots(string id)
    {
        var slots = new List<Slot>();
        var dir = new DirectoryInfo(IdFolder(id));
        if (!dir.Exists) return slots;
        foreach (var d in dir.EnumerateDirectories().Where(d => ValidSlot(d.Name)).OrderBy(d => int.Parse(d.Name[4..])))
        {
            var files = d.GetFiles("*", SearchOption.AllDirectories);
            if (files.Length == 0) continue;
            var save = files.FirstOrDefault(f => f.Name == Saves.Gt4Save);
            slots.Add(new Slot(d.Name, save?.LastWriteTime ?? files.Max(f => f.LastWriteTime), files.Sum(f => f.Length), save is not null));
        }
        return slots;
    }

    static string FreeSlot(string id)
    {
        for (int n = 1; n < 10000; n++)
            if (SlotFolder(id, "slot" + n) is var dir && (!Directory.Exists(dir) || !Directory.EnumerateFiles(dir, "*", SearchOption.AllDirectories).Any())) return "slot" + n;
        throw new InvalidOperationException("This campaign has no room for another saved game.");
    }

    /// <summary>A campaign.ini's id and name.</summary>
    internal static (string Id, string Name) Ini(TextReader text)
    {
        string id = "", name = "";
        bool ours = false;
        while (text.ReadLine() is { } line)
        {
            var t = line.Trim().TrimStart('\uFEFF');
            if (t.StartsWith('[')) ours = t.StartsWith("[campaign]", StringComparison.OrdinalIgnoreCase);
            int eq = t.IndexOf('=');
            if (!ours || eq <= 0 || t[0] is '#' or ';') continue;
            var key = t[..eq].Trim().ToLowerInvariant();
            var value = t[(eq + 1)..];
            if (value.IndexOf(" ;", StringComparison.Ordinal) is >= 0 and int note) value = value[..note];
            if (key == "id") id = value.Trim();
            else if (key == "name") name = value.Trim() is { Length: > 100 } n ? n[..100] : value.Trim();
        }
        return (id, name.Length > 0 ? name : id);
    }

    /// <summary>The campaigns in a mod's folder.</summary>
    public static List<(string Id, string Name)> In(string mod)
    {
        var found = new List<(string, string)>();
        var dir = new DirectoryInfo(Path.Combine(mod, "campaigns"));
        if (!dir.Exists) return found;
        foreach (var d in dir.EnumerateDirectories().OrderBy(d => d.Name, StringComparer.Ordinal))
        {
            var ini = new FileInfo(Path.Combine(d.FullName, "campaign.ini"));
            try
            {
                if (!ini.Exists || ini.Length > 1 << 20) continue;
                using var r = ini.OpenText();
                var c = Ini(r);
                if (ValidId(c.Id)) found.Add(c);
            }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
        }
        return found;
    }

    static bool Installed(string id) => Directory.Exists(Paths.Mods) && Directory.EnumerateDirectories(Paths.Mods).Any(m => In(m).Any(c => c.Id == id));

    // ---- the Play page

    static JsonArray? _listed; // the helper's last answer to "campaigns"

    static async Task<JsonArray> AskCampaigns() =>
        _listed = (await Ask(new JsonObject { ["cmd"] = "campaigns" }))["campaigns"]?.DeepClone() as JsonArray ?? [];

    /// <summary>The helper's campaigns, each with its saved games; and the saved games of campaigns that are gone.
    /// Without <paramref name="ask"/> the last answer serves, so that no helper is started beside a game just started;
    /// null when there is none.</summary>
    public static async Task<object?> List(bool ask = true)
    {
        var campaigns = new JsonArray();
        string error = "";
        if (!ask && _listed is null) return null;
        try
        {
            foreach (var c in ask ? await AskCampaigns() : _listed!) campaigns.Add(c?.DeepClone());
        }
        catch (Exception e) when (e is InvalidOperationException or IOException or System.ComponentModel.Win32Exception) { error = e.Message; }
        var listed = new HashSet<string>();
        foreach (var c in campaigns.OfType<JsonObject>())
        {
            var id = c["id"]?.GetValue<string>() ?? "";
            listed.Add(id);
            c["slots"] = JsonSerializer.SerializeToNode(ValidId(id) ? Slots(id) : [], Web);
        }
        var kept = Path.Combine(SaveRoot, DiscKey);
        if (Directory.Exists(kept))
            foreach (var id in Directory.EnumerateDirectories(kept).Select(d => Path.GetFileName(d)).Where(n => ValidId(n) && !listed.Contains(n)).Order(StringComparer.Ordinal))
                if (Slots(id) is { Count: > 0 } slots)
                    // (with no answer from the helper nothing is known to be gone)
                    campaigns.Add(new JsonObject
                    {
                        ["id"] = id, ["name"] = id, ["playable"] = false, ["missing"] = error.Length == 0,
                        ["problem"] = error.Length == 0 ? "Not installed. Its saved games are kept." : "",
                        ["slots"] = JsonSerializer.SerializeToNode(slots, Web),
                    });
        var settings = GameSettings.Load();
        return new { campaigns, last = settings.LastCampaign, running = Game.Running, disc = File.Exists(settings.Disc), error };
    }

    static readonly JsonSerializerOptions Web = new(JsonSerializerDefaults.Web);

    // ---- playing

    /// <summary>gt4.ini's last_campaign: "id/slot", or "" for the disc's own GT Mode.</summary>
    public static (string Id, string Slot)? Last(string value) =>
        value.Split('/') is [var id, var slot] && ValidId(id) && ValidSlot(slot) ? (id, slot) : null;

    static void Remember(string value)
    {
        var s = GameSettings.Load();
        if (s.LastCampaign == value) return;
        s.LastCampaign = value;
        s.Save();
    }

    /// <summary>What Play adds to the game's run: the last career, when that is a campaign's.</summary>
    public static Dictionary<string, string> PlayEnvironment()
    {
        if (Last(GameSettings.Load().LastCampaign) is not var (id, slot)) return [];
        if (!Installed(id))
            throw new InvalidOperationException($"The campaign played last, {id}, isn't installed or its mod is off. Switch it on in Mods, or choose Original GT Mode in Campaigns.");
        var dir = SlotFolder(id, slot);
        Directory.CreateDirectory(dir);
        return new() { ["GT4_CAMPAIGN"] = id, ["GT4_MEMCARD"] = Platform.WinePath(dir) };
    }

    /// <summary>Starts a career and makes it the one Play starts. No id: the disc's own GT Mode. No slot: a new saved game.</summary>
    public static async Task Play(string? id, string? slot, string mode = "normal")
    {
        var was = GameSettings.Load().LastCampaign;
        string now = "", made = "";
        if (!string.IsNullOrEmpty(id))
        {
            if (!ValidId(id)) throw new ArgumentException("That isn't a campaign's ID.");
            if (!string.IsNullOrEmpty(slot) && !ValidSlot(slot)) throw new ArgumentException("No such saved game.");
            var c = (await AskCampaigns()).OfType<JsonObject>().FirstOrDefault(c => c["id"]?.GetValue<string>() == id)
                ?? throw new InvalidOperationException($"The campaign {id} isn't installed any more.");
            if (c["playable"]?.GetValue<bool>() != true)
                throw new InvalidOperationException(new[] { "problem", "error" }.Select(k => c[k]?.GetValue<string>()).FirstOrDefault(t => !string.IsNullOrEmpty(t))
                    ?? "This campaign can't be played yet: check it in the editor.");
            if (string.IsNullOrEmpty(slot)) slot = FreeSlot(id);
            var dir = SlotFolder(id, slot);
            if (!Directory.Exists(dir)) made = dir;
            now = $"{id}/{slot}";
        }
        Remember(now); // (Game.Launch reads it)
        try { await Game.Launch(mode); }
        catch
        {
            Remember(was);
            try { if (made.Length > 0 && Directory.Exists(made) && !Directory.EnumerateFileSystemEntries(made).Any()) Directory.Delete(made); }
            catch (IOException) { }
            throw;
        }
    }

    public static void DeleteSave(string id, string slot)
    {
        if (Game.Running) throw new InvalidOperationException("The game is running: close it first.");
        var dir = SlotFolder(id, slot);
        if (!Directory.Exists(dir)) throw new ArgumentException("That saved game isn't there any more.");
        // a link on the way would have this delete something that isn't a campaign's save
        for (var d = new DirectoryInfo(dir); d is not null && d.FullName.Length > SaveRoot.Length; d = d.Parent)
            if (d.LinkTarget is not null) throw new InvalidOperationException($"{d.FullName} is a link: delete that saved game by hand.");
        Directory.Delete(dir, true);
        var above = IdFolder(id);
        if (!Directory.EnumerateFileSystemEntries(above).Any()) Directory.Delete(above);
        if (GameSettings.Load().LastCampaign == $"{id}/{slot}") Remember("");
    }

    // ---- the editor's test career

    /// <summary>A path the helper gave, as this side opens it: under Proton or Wine also one on the prefix's own C:.</summary>
    static string HostFolder(string path)
    {
        if (!Platform.Linux || !(path.StartsWith("C:\\", StringComparison.OrdinalIgnoreCase) || path.StartsWith("C:/", StringComparison.OrdinalIgnoreCase)))
            return Platform.HostPath(path);
        var prefix = Game.Proton() is not null ? Path.Combine(Paths.CompatData, "pfx")
            : Environment.GetEnvironmentVariable("WINEPREFIX") is { Length: > 0 } w ? w
            : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".wine");
        return Path.Combine(prefix, "drive_c", path[3..].Replace('\\', '/'));
    }

    /// <summary>The test's save is deleted afterwards, so only a folder where temporary things go is taken.</summary>
    static bool Temporary(string dir)
    {
        var roots = new List<string> { Path.GetTempPath(), SaveRoot };
        if (Platform.Linux)
        {
            roots.Add(Path.Combine(Paths.CompatData, "pfx", "drive_c", "users"));
            var w = Environment.GetEnvironmentVariable("WINEPREFIX") is { Length: > 0 } set ? set : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".wine");
            roots.Add(Path.Combine(w, "drive_c", "users"));
        }
        var how = Platform.Linux ? StringComparison.Ordinal : StringComparison.OrdinalIgnoreCase;
        return roots.Any(r => dir.StartsWith(Path.TrimEndingDirectorySeparator(Path.GetFullPath(r)) + Path.DirectorySeparatorChar, how))
            && new DirectoryInfo(dir).LinkTarget is null;
    }

    /// <summary>Starts the editor's temporary career. The helper stays (it holds the editor's page and undo steps); the
    /// folder goes once the game has closed, and then <paramref name="ended"/> is called.</summary>
    public static async Task Test(string campaign, string folder, Action? ended = null)
    {
        if (!ValidId(campaign)) throw new ArgumentException("That isn't a campaign's ID.");
        if (folder.Length == 0) throw new ArgumentException("No folder for the test's saved game.");
        var dir = Path.TrimEndingDirectorySeparator(Path.GetFullPath(HostFolder(folder)));
        if (!Temporary(dir) || !Directory.Exists(dir)) throw new ArgumentException($"{dir} isn't a temporary folder for a test.");
        await Garage.Stop();
        Game.OnlyOne(); // (before the folder is ours to delete: it may be the running test's)
        Process? game = null;
        try
        {
            if (!File.Exists(Paths.Exe)) throw new InvalidOperationException($"{Paths.ExeName} is missing from this install.");
            var disc = GameSettings.Load().Disc;
            if (!File.Exists(disc)) throw new InvalidOperationException("Pick your Gran Turismo 4 disc image first (Options, Disc).");
            var env = new Dictionary<string, string> { ["GT4_CAMPAIGN"] = campaign, ["GT4_MEMCARD"] = Platform.WinePath(dir), ["GT4_CAMPAIGN_TEST"] = "1" };
            await Game.Start(Paths.Exe, disc, Paths.Log, env: env, fallback: true, running: p => game = Process.GetProcessById(p.Id));
        }
        catch
        {
            game?.Dispose();
            await Remove(dir);
            throw;
        }
        _ = Task.Run(async () =>
        {
            try
            {
                if (game is not null) await game.WaitForExitAsync();
                while (Game.Running) await Task.Delay(1000); // (the 64-bit game is two processes)
            }
            catch (Exception e) { LauncherLog.Note($"campaigns: the test could not be watched: {e.Message}"); }
            game?.Dispose();
            await Remove(dir);
            ended?.Invoke();
        });

        static async Task Remove(string dir)
        {
            for (int i = 0; i < 10 && Directory.Exists(dir); i++)
                try { Directory.Delete(dir, true); }
                catch (Exception e) when (e is IOException or UnauthorizedAccessException) { await Task.Delay(200); }
        }
    }
}
