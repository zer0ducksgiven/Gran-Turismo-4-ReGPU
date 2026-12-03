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

    public Bridge(PhotinoWindow window)
    {
        _window = window;
        window.RegisterWebMessageReceivedHandler((_, text) => OnMessage(text));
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

    async Task<object?> Run(string cmd, JsonNode? a)
    {
        switch (cmd)
        {
            case "state": return State();
            case "save":
                {
                    var s = a.Deserialize<GameSettings>(Json) ?? throw new ArgumentException("No settings.");
                    s.Disc = GameSettings.Load().Disc; // picked with disc.pick only
                    s.Save();
                    return State();
                }
            case "launch":
                {
                    var s = a?["settings"]?.Deserialize<GameSettings>(Json);
                    if (s is not null) { s.Disc = GameSettings.Load().Disc; s.Save(); }
                    Game.Launch();
                    return null;
                }
            case "disc.pick":
                {
                    var files = await _window.ShowOpenFileAsync("Choose your Gran Turismo 4 disc image", null, false,
                        [("PS2 disc images", ["*.iso", "*.bin", "*.img"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return State();
                    var file = files[0];
                    if (file.Contains('#')) throw new ArgumentException("The game can't read a path with # in it: move or rename the image.");
                    if (!Game.IsDiscImage(file)) throw new ArgumentException($"{Path.GetFileName(file)} isn't a PS2 DVD image (an .iso of the disc).");
                    var s = GameSettings.Load();
                    s.Disc = file;
                    s.Save();
                    return State();
                }
            case "font.pick":
                {
                    var files = await _window.ShowOpenFileAsync("Choose a font for the game's text", null, false,
                        [("Fonts", ["*.ttf", "*.otf", "*.ttc"]), ("All files", ["*.*"])]);
                    if (files is not { Length: > 0 }) return State();
                    if (files[0].Contains('#')) throw new ArgumentException("The game can't read a path with # in it: move or rename the font.");
                    var s = GameSettings.Load();
                    s.UiFont = files[0];
                    s.Save();
                    return State();
                }
            case "open":
                {
                    var path = a?.GetValue<string>() switch
                    {
                        "install" => Paths.Root,
                        "game" => Paths.GameDir,
                        "memcard" => Directory.CreateDirectory(Paths.MemoryCard).FullName,
                        "disc" => Path.GetDirectoryName(GameSettings.Load().Disc) is { Length: > 0 } d && Directory.Exists(d) ? d : throw new ArgumentException("No disc image picked."),
                        _ => throw new ArgumentException("Unknown folder."),
                    };
                    Platform.OpenFolder(path);
                    return null;
                }
            case "log":
                {
                    if (!File.Exists(Paths.Log)) throw new InvalidOperationException("No gt4.log yet: it's written when the game runs.");
                    System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(Paths.Log) { UseShellExecute = true });
                    return null;
                }
            case "url":
                {
                    var url = a?.GetValue<string>() ?? "";
                    if (!url.StartsWith("https://github.com/", StringComparison.OrdinalIgnoreCase)) throw new ArgumentException("Only GitHub links open from here.");
                    Platform.OpenUrl(url);
                    return null;
                }
            case "sound.ok":
                {
                    var disc = GameSettings.Load().Disc;
                    var wav = await Task.Run(() => DiscSound.Ok(disc));
                    return "data:audio/wav;base64," + Convert.ToBase64String(wav);
                }
            case "update.check":
                _latest = await Updater.LatestAsync();
                return UpdateInfo();
            case "update.apply":
                {
                    _latest ??= await Updater.LatestAsync();
                    var applied = await Updater.DownloadAndApplyAsync(_latest, (p, text) => Push("progress", new { p, text }));
                    return new { applied.Files, applied.LauncherChanged, update = UpdateInfo(), state = State() };
                }
            case "restart":
                System.Diagnostics.Process.Start(Environment.ProcessPath!);
                _window.Invoke(_window.Close);
                return null;
            default:
                throw new ArgumentException($"Unknown command {cmd}.");
        }
    }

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
            hasPatch = _latest?.PatchUrl is not null,
            available = _latest is not null && Updater.IsNewer(_latest.Version, installed),
            repo = Updater.Repo,
        };
    }

    static object State()
    {
        var settings = GameSettings.Load();
        var resolutions = Options.Resolutions();
        if (!resolutions.Contains(settings.Resolution)) resolutions.Add(settings.Resolution); // a size set by hand
        var scales = Options.RenderScale.Select(x => new { value = x.Value, name = x.Name }).ToList();
        if (!Options.RenderScale.Any(x => x.Value == settings.RenderScale))
            scales.Add(new { value = settings.RenderScale, name = $"{settings.RenderScale:0.##}x (set in gt4.ini)" });
        var mc = Path.Combine(Paths.MemoryCard, "port0");
        return new
        {
            settings,
            version = Updater.InstalledVersion(),
            paths = new { root = Paths.Root, game = Paths.GameDir, settings = Paths.SettingsFile, memcard = mc },
            checks = new
            {
                exe = File.Exists(Paths.Exe),
                disc = File.Exists(settings.Disc),
                discName = string.IsNullOrEmpty(settings.Disc) ? "" : Path.GetFileName(settings.Disc),
                save = Directory.Exists(mc) && Directory.EnumerateDirectories(mc, "BASCUS-97328*").Any(),
                running = Game.Running,
            },
            options = new
            {
                resolutions,
                aspects = Options.Aspects.Select(x => new { value = x.Value, name = x.Name }),
                fps = Options.Fps,
                renderScale = scales,
                uiUpscale = Options.UiUpscale.Select(x => new { value = x.Value, name = x.Name, scale = x.Scale }),
                fonts = Options.InstalledFonts().Where(f => f != Options.BundledFont),
                bundledFont = Options.BundledFont,
            },
        };
    }
}
