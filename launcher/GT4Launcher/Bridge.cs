using System.Text.Json;
using System.Text.Json.Nodes;
using Photino.NET;

namespace GT4Launcher;

/// <summary>
/// The page's calls: { id, cmd, args } over the window's message channel (wwwroot/host.js), answered with
/// { id, ok, result | error }. Progress goes out as { event, data }. As the FM2 and PGR4 launchers.
/// </summary>
public sealed class Bridge
{
    static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web);
    readonly PhotinoWindow _window;
    Updater.Release? _latest;
    DateTime _lastAsked; // the Spec II page's own release lookups
    readonly WheelWatch _watch;
    bool _watching;
    readonly Pads _pads;

    public Bridge(PhotinoWindow window)
    {
        _window = window;
        // the wheel's live inputs: each line from gt4pc --wheel-watch is already JSON
        _watch = new WheelWatch(line => { if (line.StartsWith("{")) _window.SendWebMessage("{\"event\":\"wheel\",\"data\":" + line + "}"); });
        _pads = new Pads(now => Push("pads", now)); // (Linux only: WebView2 has the Gamepad API)
        window.RegisterWebMessageReceivedHandler((_, text) => OnMessage(text));
    }

    // File dialogs: GTK's on Linux, where a filter's patterns are matched with case (GT4.ISO isn't *.iso), "*.*"
    // leaves out names without a dot, and a save dialog doesn't add the extension.
    static (string Name, string[] Extensions)[] Filters((string Name, string[] Extensions)[] filters) => !Platform.Linux ? filters
        : [.. filters.Select(f => (f.Name, f.Extensions.Contains("*.*") ? ["*"] : f.Extensions.Concat(f.Extensions.Select(e => e.ToUpperInvariant())).Distinct().ToArray()))];

    Task<string[]> OpenFiles(string title, string? folder, bool multi, (string Name, string[] Extensions)[] filters) =>
        _window.ShowOpenFileAsync(title, folder, multi, Filters(filters));

    async Task<string?> SaveFile(string title, string name, (string Name, string[] Extensions)[] filters)
    {
        var file = await _window.ShowSaveFileAsync(title, name, Filters(filters));
        var ext = Path.GetExtension(name);
        return Platform.Linux && !string.IsNullOrEmpty(file) && ext.Length > 0 && !file.EndsWith(ext, StringComparison.OrdinalIgnoreCase) ? file + ext : file;
    }

    async void OnMessage(string text)
    {
        JsonNode? msg;
        try { msg = JsonNode.Parse(text); } catch { return; }
        var id = msg?["id"]?.GetValue<int>() ?? 0;
        var cmd = msg?["cmd"]?.GetValue<string>() ?? "";
        var args = msg?["args"];
        try
        {
            var result = await Run(cmd, args);
            Post(new { id, ok = true, result });
        }
        catch (Exception ex)
        {
            Post(new { id, ok = false, error = ex.Message });
        }
    }

    // Photino takes messages from any thread (update progress comes from a worker).
    void Post(object o) => _window.SendWebMessage(JsonSerializer.Serialize(o, Json));
    void Push(string name, object data) => Post(new { @event = name, data });

    static Download Extra(string cmd) => cmd.StartsWith("photos") ? Downloads.CarPhotos : Downloads.Interiors;

    async Task<object?> Run(string cmd, JsonNode? a)
    {
        switch (cmd)
        {
            case "state": return State();
            case "trace": LauncherLog.Note("page: " + a?.GetValue<string>()); return null;
            case "save":
                {
                    GameSettings.FromPage(a, Json).Save();
                    return State();
                }
            case "launch":
                {
                    var wasWatching = _watching;
                    _watch.Stop();
                    _watching = false;
                    if (a?["settings"] is not null) GameSettings.FromPage(a, Json).Save();
                    try { await Game.Launch(a?["mode"]?.GetValue<string>() ?? "normal"); }
                    catch { if (wasWatching) try { _watch.Start(); _watching = true; } catch { } throw; }
                    return null;
                }
            case "disc.pick":
                {
                    var files = await OpenFiles("Choose your Gran Turismo 4 disc image", null, false,
                        [("PS2 disc images", ["*.iso", "*.chd", "*.bin", "*.img"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return State();
                    return TakeDisc(files[0]);
                }
            case "disc.find": return await Task.Run(() => Discs.Find());
            case "disc.look": return Discs.Look(GameSettings.Load().Disc is { Length: > 0 } image && File.Exists(image) ? image : throw new ArgumentException("No disc image picked."));
            case "disc.use": return TakeDisc(Str(a, "path"));
            case "font.pick":
                {
                    var files = await OpenFiles("Choose a font for the game's text", null, false,
                        [("Fonts", ["*.ttf", "*.otf", "*.ttc"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return State();
                    if (files[0].Contains('#')) throw new ArgumentException("The game can't read a path with # in it: move or rename the font.");
                    var s = GameSettings.Load();
                    s.UiFont = files[0];
                    s.Save();
                    return State();
                }
            case "europe.pick": // the European disc, for its music: picking one chooses that soundtrack
                {
                    var files = await OpenFiles("Choose your European Gran Turismo 4 disc image", null, false,
                        [("PS2 disc images", ["*.iso", "*.bin", "*.img"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return State();
                    if (Discs.EuropeProblem(files[0]) is { } wrong) throw new ArgumentException(wrong);
                    var s = GameSettings.Load();
                    (s.EuropeDisc, s.Soundtrack) = (files[0], "europe");
                    s.Save();
                    return State();
                }
            // ---- the GT2 music pack (Gt2Music.cs)
            case "gt2.state": return Gt2Music.State();
            case "gt2.install": // null: cancelled
                {
                    var files = await OpenFiles("Choose your Gran Turismo 2 GT Mode (Simulation) disc image", null, false,
                        [("PS1 disc images", ["*.cue", "*.bin", "*.iso", "*.img"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return null;
                    await Task.Run(() => Gt2Music.Install(files[0]));
                    return Gt2Music.State();
                }
            case "gt2.remove":
                await Task.Run(Gt2Music.Remove);
                return Gt2Music.State();
            // ---- mods (Mods.cs)
            case "mods.state": return await Task.Run(Mods.State);
            case "mods.add": // null: cancelled
                {
                    bool folder = a?["folder"]?.GetValue<bool>() == true;
                    var picked = folder
                        ? await _window.ShowOpenFolderAsync("Choose a mod's folder", null, false)
                        : await OpenFiles("Choose mods: zips, or a mod's files", null, true, [("Mods and their files", ["*.*"]), ("Zips", ["*.zip"])]);
                    if (picked is not { Length: > 0 }) return null;
                    return await Task.Run(async () => { Mods.Begin(picked, folder); return await Mods.Continue(); });
                }
            case "mods.answer":
                return await Task.Run(async () => { Mods.Answer(Str(a, "kind"), Str(a, "file"), Str(a, "value")); return await Mods.Continue(); });
            case "mods.cancel":
                Mods.Cancel();
                return null;
            case "mods.set":
                await Task.Run(() => Mods.Set(Str(a, "name"), a?["on"]?.GetValue<bool>() == true));
                return await Task.Run(Mods.State);
            case "mods.choose": // { name, features: { key: bool }, options: { key: word } }, or { name, defaults: true }
                await Task.Run(() =>
                {
                    if (a?["defaults"]?.GetValue<bool>() == true) Mods.Defaults(Str(a, "name"));
                    if (a?["features"] is null && a?["options"] is null) return;
                    Mods.Choose(Str(a, "name"), a?["features"]?.AsObject().ToDictionary(f => f.Key, f => f.Value?.GetValue<bool>() == true) ?? [],
                        a?["options"]?.AsObject().ToDictionary(o => o.Key, o => o.Value?.GetValue<string>() ?? "") ?? []);
                });
                return await Task.Run(Mods.State);
            case "mods.remove":
                await Task.Run(() => Mods.Remove(Str(a, "name")));
                return await Task.Run(Mods.State);
            case "wheel.probe": // the wheels; with seconds, the axis moved in them
                return await Wheels.Probe(Math.Clamp(a?["seconds"]?.GetValue<double>() ?? 0, 0, 10));
            case "wheel.watch": // the wheel's live inputs as "wheel" events (force: on a wheel page; otherwise only when a wheel may be there)
                if (a?["on"]?.GetValue<bool>() == true)
                {
                    bool force = a?["force"]?.GetValue<bool>() != false;
                    if (force || WheelWatch.ShouldStart()) { _watch.Start(); _watching = true; }
                }
                else { _watch.Stop(); _watching = false; }
                return null;
            case "wheel.pull": // the setup: one push to the left (the watch lets go of the wheel meanwhile)
                {
                    if (Game.Running) throw new InvalidOperationException("Close the game first.");
                    _watch.Stop();
                    try { await Wheels.Pull(Str(a, "device")); } finally { if (_watching) try { _watch.Start(); } catch { } }
                    return null;
                }
            case "wheel.bindings":
                {
                    var (map, names) = WheelBindings.Load();
                    return new { bindings = map, names, running = Game.Running };
                }
            case "wheel.saveBindings":
                {
                    var map = a?["bindings"].Deserialize<Dictionary<string, List<string>>>(Json) ?? [];
                    var names = a?["names"].Deserialize<Dictionary<string, string>>(Json) ?? [];
                    WheelBindings.Save(map, names);
                    return new { running = Game.Running };
                }
            case "open":
                {
                    var path = a?.GetValue<string>() switch
                    {
                        "install" => Paths.Root,
                        "game" => Paths.GameDir,
                        "memcard" => Directory.CreateDirectory(Paths.MemoryCard).FullName,
                        "textures" => Directory.CreateDirectory(Paths.Textures).FullName,
                        "midi" => Directory.CreateDirectory(Paths.Midi).FullName,
                        "mp3" => Directory.CreateDirectory(Paths.Mp3).FullName,
                        "mods" => Directory.CreateDirectory(Paths.Mods).FullName,
                        "specii" => Directory.CreateDirectory(SpecII.Dir).FullName,
                        "disc" => Path.GetDirectoryName(GameSettings.Load().Disc) is { Length: > 0 } d && Directory.Exists(d) ? d : throw new ArgumentException("No disc image picked."),
                        _ => throw new ArgumentException("Unknown folder."),
                    };
                    Platform.OpenFolder(path);
                    return null;
                }
            case "log":
                {
                    if (!File.Exists(Paths.Log)) throw new InvalidOperationException("No gt4.log yet: it's written when the game runs.");
                    Platform.OpenFile(Paths.Log);
                    return null;
                }
            case "report.preview": return new { log = Reports.LogPreview(), system = Reports.GetSystem() };
            case "report.send":
                return await Reports.SendBugAsync(Str(a, "title"), Str(a, "description"), a?["contact"]?.GetValue<string>() ?? "",
                    a?["withLog"]?.GetValue<bool>() ?? false);
            case "url":
                {
                    var url = a?.GetValue<string>() ?? "";
                    if (!url.StartsWith("https://github.com/", StringComparison.OrdinalIgnoreCase)) throw new ArgumentException("Only GitHub links open from here.");
                    Platform.OpenUrl(url);
                    return null;
                }
            // ---- campaigns (Campaigns.cs)
            case "campaign.editor": // a request of the helper's: { cmd, ... }
                return await Campaigns.Ask(a as JsonObject ?? throw new ArgumentException("No request."));
            case "campaign.list": return await Campaigns.List();
            case "campaign.play": // { id, slot|null }; no id: the disc's own GT Mode
                {
                    var wasWatching = _watching;
                    _watch.Stop();
                    _watching = false;
                    if (a?["settings"] is not null) GameSettings.FromPage(a, Json).Save(); // (as for "launch")
                    try { await Campaigns.Play(a?["id"]?.GetValue<string>(), a?["slot"]?.GetValue<string>(), a?["mode"]?.GetValue<string>() ?? "normal"); }
                    catch { if (wasWatching) try { _watch.Start(); _watching = true; } catch { } throw; }
                    return await Campaigns.List(ask: false); // (the helper ended for the game)
                }
            case "campaign.deleteSave":
                Campaigns.DeleteSave(Str(a, "id"), Str(a, "slot"));
                return await Campaigns.List();
            case "campaign.pickFile": // { mode: "save"|"open", name, filters: [[name, "ext;ext"]] }; null: cancelled
                {
                    var name = a?["name"]?.GetValue<string>() ?? "";
                    var filters = (a?["filters"] as JsonArray ?? []).Select(f => (Name: f![0]!.GetValue<string>(),
                        Extensions: f[1]!.GetValue<string>().Split(';', StringSplitOptions.RemoveEmptyEntries).Select(e => "*." + e).ToArray())).ToArray();
                    var file = a?["mode"]?.GetValue<string>() == "save"
                        ? await SaveFile("Save the file", name, filters)
                        : (await OpenFiles("Choose a file", null, false, filters)).FirstOrDefault();
                    // (in the form the helper opens it: under Proton a path of the game's)
                    return string.IsNullOrEmpty(file) ? null : Platform.WinePath(file);
                }
            case "campaign.test": // { campaign, folder }: the editor's "launch"
                {
                    var wasWatching = _watching;
                    _watch.Stop();
                    _watching = false;
                    var id = Str(a, "campaign");
                    try { await Campaigns.Test(id, Str(a, "folder"), () => Push("campaign", new { test = "ended", campaign = id })); }
                    catch { if (wasWatching) try { _watch.Start(); _watching = true; } catch { } throw; }
                    return null;
                }
            // ---- the menus' sounds, songs and garage, all out of the player's disc (DiscSound.cs, MenuMusic.cs, Garage.cs)
            case "sound.menu":
                {
                    var disc = GameSettings.Load().Disc;
                    return (await Task.Run(() => DiscSound.All(disc))).ToDictionary(s => s.Key, s => Convert.ToBase64String(s.Value));
                }
            case "music.list":
                {
                    var disc = GameSettings.Load().Disc;
                    var artist = await Task.Run(() => MenuMusic.Artist(disc));
                    return MenuMusic.Tracks.Select(t => new { name = t.Name, artist });
                }
            case "music.song": // answered with where the page finds it (Web.Song)
                {
                    var disc = GameSettings.Load().Disc;
                    int n = Math.Clamp(a?["track"]?.GetValue<int>() ?? 0, 0, MenuMusic.Tracks.Length - 1);
                    Web.Song = await Task.Run(() => MenuMusic.Render(disc, n));
                    return $"song.wav?n={n}&t={Environment.TickCount64}";
                }
            case "pads.watch":
                _pads.Start();
                return Platform.Linux;
            case "pads.fine":
                _pads.Fine = a?["on"]?.GetValue<bool>() == true;
                return null;
            case "window.full":
                {
                    bool full = a?["on"]?.GetValue<bool>() == true;
                    _window.Invoke(() => { if (_window.FullScreen != full) _window.SetFullScreen(full); });
                    return null;
                }
            case "exit":
                _watch.Stop();
                _watching = false;
                Campaigns.Stop();
                _ = Garage.Stop().ContinueWith(_ => _window.Invoke(_window.Close));
                return null;
            case "garage.state": return Garage.State();
            case "garage.make":
                await Garage.Make(text => Push("garage", new { text }));
                return Garage.State();
            case "update.check":
                _latest = await Updater.LatestAsync();
                return UpdateInfo();
            case "update.apply":
                {
                    // (the patch is the Windows install's files; a Mac gets its own zip, Updater.ApplyMac)
                    if (Platform.Linux) throw new InvalidOperationException("On Linux, download GT4-ReGPU-Linux from the release page and unpack it over this folder.");
                    _latest ??= await Updater.LatestAsync();
                    using var hold = Campaigns.Hold(); // a running helper would lock gt4pc.exe
                    var applied = await Updater.DownloadAndApplyAsync(_latest, (p, text) => Push("progress", new { p, text }));
                    return new { applied.Files, applied.LauncherChanged, update = UpdateInfo(), state = State() };
                }
            case "interiors.state" or "photos.state": return Extra(cmd).State();
            case "interiors.get" or "photos.get": // { done: false }: stopped
                {
                    int told = -1;
                    var done = await Extra(cmd).GetAsync(p => { if ((int)(p * 100) is var now && now != told) Push(cmd.Split('.')[0], new { p = (told = now) / 100.0 }); });
                    return new { done, state = Extra(cmd).State() };
                }
            case "interiors.stop" or "photos.stop": Extra(cmd).Stop(); return null;
            case "interiors.remove" or "photos.remove": Extra(cmd).Remove(); return Extra(cmd).State();
            case "saves.list": return SavesState();
            case "saves.use":
                Saves.SetActive(Str(a, "name"));
                return SavesState();
            case "saves.useSpecII":
                Saves.SetSpecII(Str(a, "name"));
                return SavesState();
            case "saves.cheats":
                Saves.SetCheats(Str(a, "name"), a!["cheats"].Deserialize<Cheats>(Json)!);
                return SavesState();
            case "saves.create": return Named(Saves.Create(Str(a, "name")));
            case "saves.duplicate": return Named(Saves.Duplicate(Str(a, "name"), Str(a, "newName")));
            case "saves.rename": return Named(Saves.Rename(Str(a, "name"), Str(a, "newName")));
            case "saves.delete":
                Saves.Delete(Str(a, "name"));
                return SavesState();
            case "saves.backup":
                Saves.MakeBackup(Str(a, "name"));
                return SavesState();
            case "saves.restore": return Named(Saves.Restore(Str(a, "file")));
            case "saves.deleteBackup":
                Saves.DeleteBackup(Str(a, "file"));
                return SavesState();
            case "saves.copy":
                Saves.CopySave(Str(a, "from"), Str(a, "into"));
                return SavesState();
            case "saves.import":
                {
                    var files = await OpenFiles("Choose a memory card or a save to import", null, false,
                        [("Memory cards and saves", ["*.ps2", "*.mcd", "*.mc2", "*.bin", "*.psu", "*.zip"]), ("PCSX2 memory cards", ["*.ps2"]),
                         ("PS2 saves (.psu)", ["*.psu"]), ("Zips made here", ["*.zip"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return null;
                    return Named(await Task.Run(() => Saves.Import(files[0])));
                }
            case "saves.importFolder":
                {
                    var dirs = await _window.ShowOpenFolderAsync("Choose a PCSX2 folder memory card, or a save's folder", null, false);
                    if (dirs is not { Length: > 0 }) return null;
                    return Named(await Task.Run(() => Saves.Import(dirs[0])));
                }
            case "saves.convertSpecII":
                {
                    var made = await Task.Run(() => Saves.ConvertSpecII(Str(a, "name")));
                    return new { made.Name, state = SavesState(), made.NeedsDisc, made.NeedsZtune, made.Summary, made.Notes };
                }
            case "saves.export":
                {
                    var name = Str(a, "name");
                    var file = await SaveFile($"Export the {name} memory card", $"GT4 {name}.zip",
                        [("Zip", ["*.zip"])]);
                    if (string.IsNullOrEmpty(file)) return false;
                    await Task.Run(() => Saves.Export(name, file));
                    return true;
                }
            case "saves.exportPsu":
                {
                    var name = Str(a, "name");
                    var file = await SaveFile($"Export the GT4 save on {name} as a .psu", $"{Saves.Gt4Save}.psu",
                        [("PS2 save", ["*.psu"])]);
                    if (string.IsNullOrEmpty(file)) return false;
                    Saves.ExportPsu(name, file);
                    return true;
                }
            case "saves.open":
                {
                    var name = a?["name"]?.GetValue<string>();
                    var dir = name is null ? Directory.CreateDirectory(Saves.Backups).FullName : Path.Combine(Saves.Root, name);
                    if (!Directory.Exists(dir)) Directory.CreateDirectory(dir);
                    Platform.OpenFolder(dir);
                    return null;
                }
            // ---- Spec II page (SpecII.cs)
            case "specii.state":
                // the startup update check failed (offline) or hasn't answered: ask again, at most once a minute
                if (_latest is null && DateTime.UtcNow - _lastAsked > TimeSpan.FromMinutes(1))
                {
                    _lastAsked = DateTime.UtcNow;
                    try { _latest = await Updater.LatestAsync(); } catch { }
                }
                return SpecII.State(_latest);
            case "specii.disc":
                {
                    var files = await OpenFiles("Choose your Spec II 1.10 disc image", null, false,
                        [("PS2 disc images", ["*.iso"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return SpecII.State(_latest);
                    await Task.Run(() => SpecII.SetDisc(files[0], (p, text) => Push("specii", new { p, text })));
                    return SpecII.State(_latest);
                }
            case "specii.launch":
                {
                    var wasWatching = _watching;
                    _watch.Stop();
                    _watching = false;
                    if (a?["settings"] is not null) GameSettings.FromPage(a, Json).Save();
                    if (_latest is null) try { _latest = await Updater.LatestAsync(); } catch { } // offline: the installed exe, if any
                    try
                    {
                        await SpecII.EnsureExeAsync(_latest, (p, text) => Push("specii", new { p, text }));
                        await SpecII.Launch();
                    }
                    catch { if (wasWatching) try { _watch.Start(); _watching = true; } catch { } throw; }
                    return null;
                }
            case "specii.log":
                {
                    if (!File.Exists(SpecII.Log)) throw new InvalidOperationException("No Spec II gt4.log yet: it's written when Spec II runs.");
                    Platform.OpenFile(SpecII.Log);
                    return null;
                }
            case "restart":
                Campaigns.Stop();
                Platform.StartLauncher();
                _window.Invoke(_window.Close);
                return null;
            default:
                throw new ArgumentException($"Unknown command {cmd}.");
        }
    }

    object TakeDisc(string file)
    {
        if (Discs.Problem(file) is { } wrong) throw new ArgumentException(wrong);
        var s = GameSettings.Load();
        s.Disc = file;
        s.Save();
        return State();
    }

    static string Str(JsonNode? a, string key) => a?[key]?.GetValue<string>() ?? throw new ArgumentException($"No {key}.");

    static object SavesState() => new { cards = Saves.List(), backups = Saves.ListBackups(), running = Game.Running, folder = Saves.Root, speciiInstalled = File.Exists(SpecII.Exe) };
    static object Named(string name) => new { name, state = SavesState() };

    object UpdateInfo()
    {
        var installed = Updater.InstalledVersion();
        return new
        {
            installed,
            latest = _latest?.Version,
            name = _latest?.Name,
            notes = _latest?.Notes,
            page = _latest?.Page,
            published = _latest?.Published,
            patchBytes = _latest?.PatchBytes ?? 0,
            hasPatch = !Platform.Linux && _latest?.PatchUrl is not null,
            available = _latest is not null && Updater.IsNewer(_latest.Version, installed),
            repo = Updater.Repo,
        };
    }

    /// <summary>What the game said last of its built-in mods (mods_status.json, src/hal/modules.cpp): the features it could not apply, and why.</summary>
    static JsonNode? ModuleStatus()
    {
        try { return JsonNode.Parse(File.ReadAllText(Path.Combine(Path.GetDirectoryName(Paths.SettingsFile)!, "mods_status.json"))); }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or JsonException) { return null; }
    }

    static object State()
    {
        var settings = GameSettings.Load();
        var resolutions = Options.Resolutions();
        if (!resolutions.Contains(settings.Resolution)) resolutions.Add(settings.Resolution); // a size set by hand
        var scales = Options.RenderScale.Select(x => new { value = x.Value, name = x.Name }).ToList();
        if (!Options.RenderScale.Any(x => x.Value == settings.RenderScale))
            scales.Add(new { value = settings.RenderScale, name = $"{settings.RenderScale:0.##}x (set in gt4.ini)" });
        var mc = Path.Combine(Paths.MemoryCard, Saves.ActiveName);
        return new
        {
            settings,
            shown = settings, // as the page got them: it sends them back with what it changed (GameSettings.FromPage)
            moduleStatus = ModuleStatus(),
            platform = Platform.Mac ? "mac" : Platform.Linux ? "linux" : "windows",
            runner = Game.Runner,
            bigPicture = Web.BigPicture,
            silent = Environment.GetEnvironmentVariable("GT4_AUDIO") == "0", // (tests, as for the game)
            version = Updater.InstalledVersion(),
            paths = new { root = Paths.Root, game = Paths.GameDir, settings = Paths.SettingsFile, memcard = mc },
            checks = new
            {
                exe = File.Exists(Paths.Exe),
                disc = File.Exists(settings.Disc),
                discName = string.IsNullOrEmpty(settings.Disc) ? "" : Path.GetFileName(settings.Disc),
                europeDisc = File.Exists(settings.EuropeDisc),
                europeDiscName = string.IsNullOrEmpty(settings.EuropeDisc) ? "" : Path.GetFileName(settings.EuropeDisc),
                save = File.Exists(Path.Combine(mc, Saves.Gt4Save, Saves.Gt4Save)),
                card = Saves.ActiveName,
                running = Game.Running,
                openxr = Game.VrBuilt,
                specii = SpecII.Installed,
            },
            options = new
            {
                experiences = GameSettings.Experiences.Select(x => new { key = x.Key, patch = GameSettings.ExperiencePatch(x.Key, Json) }),
                profiles = new[] { "enhanced", "original", "original_hd" }.Select(GameSettings.ProfilePatch),
                resolutions,
                aspects = Options.Aspects.Select(x => new { value = x.Value, name = x.Name }),
                fps = Options.Fps,
                physicsHz = Options.PhysicsHz,
                menuFps = Options.MenuFps,
                gridCars = Options.GridCars,
                lapMultipliers = Options.LapMultipliers,
                aiDrivers = Options.AiDrivers.Select(x => new { value = x.Value, name = x.Name }),
                aiStrengths = Options.AiStrengths,
                startTypes = Options.StartTypes.Select(x => new { value = x.Value, name = x.Name }),
                padLayouts = Options.PadLayouts.Select(x => new { value = x.Value, name = x.Name }),
                drivingAids = Options.DrivingAids.Select(x => new { value = x.Value, name = x.Name }),
                raceGauges = Options.RaceGauges.Select(x => new { value = x.Value, name = x.Name, about = x.About }),
                renderScale = scales,
                carDetails = Options.CarDetails.Select(x => new { value = x.Value, name = x.Name }),
                uiUpscale = Options.UiUpscale.Select(x => new { value = x.Value, name = x.Name, scale = x.Scale }),
                fonts = Options.InstalledFonts().Where(f => f != Options.BundledFont),
                bundledFont = Options.BundledFont,
                tripleFov = Options.TripleFov.Select(x => new { value = x.Value, name = x.Name }),
                tripleResolutions = Options.TripleResolutions(),
                vrModes = Options.VrModes.Select(x => new { value = x.Value, name = x.Name }),
            },
        };
    }
}
