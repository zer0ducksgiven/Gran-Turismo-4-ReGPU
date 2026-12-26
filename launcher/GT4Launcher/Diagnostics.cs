using System.Globalization;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace GT4Launcher;

// Build a new document from known records. Never fall back to forwarding the input,
// even for a crash, an old build, a malformed line or a log with no recognized events.
internal static class Diagnostics
{
    static string Resource(string name)
    {
        using var r = new StreamReader(typeof(Diagnostics).Assembly.GetManifestResourceStream(name)!);
        return r.ReadToEnd();
    }

    static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
    static readonly Dictionary<string, (double Low, double High)> Limits =
        Regex.Matches(Resource("report_settings.inc"), @"(?m)^REPORT\((\w+), [^,]+, ([-.\d]+), ([-.\d]+)\)")
            .ToDictionary(m => m.Groups[1].Value, m => (double.Parse(m.Groups[2].Value, Inv), double.Parse(m.Groups[3].Value, Inv)));

    static HashSet<string> Keys(string text) => Regex.Matches(text, "(?m)^ +\\{ \"([a-z0-9_]+)\"")
        .Select(m => m.Groups[1].Value).ToHashSet();
    static readonly HashSet<string> Evo = Keys(Resource("vspec_features.h"));
    static readonly string[] Module = Resource("rygar_features.h").Split("ModuleOption kOptions[]");
    static readonly HashSet<string> Rygar = Keys(Module[0]), Options = Keys(Module[1]);

    // The exported text is the preview and is capped below the existing page's 60k limit.
    public static string Build(IEnumerable<string> lines, bool legacy, string launcher, string? launch = null)
    {
        var settings = new SortedDictionary<string, double>();
        var requested = new Dictionary<string, double>();
        var runtime = new SortedDictionary<string, string>();
        if (launch != null && Regex.IsMatch(launch, @"^(?:starting|started|failed|exit_[A-F0-9]{8})$"))
            runtime["launch"] = launch;
        var options = new SortedDictionary<string, double>();
        var evoOff = new SortedSet<string>();
        var rygarOff = new SortedSet<string>();
        var events = new Queue<string>();
        var performance = new Queue<string>();
        var stack = new List<string>();
        var race = new Dictionary<string, object>();
        string exit = "no_exit_record", game = "unknown";
        double last = 0;
        foreach (var line in lines)
        {
            if (line.Length > 2200 || !line.StartsWith('[')) continue;
            int end = line.IndexOf("] ", StringComparison.Ordinal);
            if (end < 2 || end > 16 || !double.TryParse(line.AsSpan(1, end - 1), NumberStyles.Number, Inv, out var time) || time < 0) continue;
            last = Math.Max(last, time);
            var msg = line[(end + 2)..].TrimEnd();
            void Note(string label)
            {
                if (events.Count >= 128) events.Dequeue();
                events.Enqueue(time.ToString("0.000", Inv) + "  " + label);
            }
            if (msg.StartsWith("diagnostics: "))
            {
                string data = msg[13..];
                var fields = data.Split(' ');
                if (fields[0] is "requested" or "resolved" or "updated" or "rygar_option")
                {
                    foreach (var field in fields.Skip(1))
                    {
                        var pair = field.Split('=');
                        if (pair.Length != 2 || !double.TryParse(pair[1], NumberStyles.Float, Inv, out var value) || !double.IsFinite(value)) continue;
                        var key = pair[0];
                        if (fields[0] == "rygar_option")
                        {
                            if (Options.Contains(key) && value is >= -10000 and <= 10000) options[key] = value;
                            continue;
                        }
                        if (!Limits.TryGetValue(key, out var range) || value < range.Low || value > range.High) continue;
                        if (fields[0] == "requested") requested[key] = value;
                        else
                        {
                            if (fields[0] == "updated" && settings.GetValueOrDefault(key) != value) Note($"changed {key}={value.ToString(Inv)}");
                            settings[key] = value;
                        }
                    }
                }
                else if (Regex.IsMatch(data, @"^frames=\d+ fps=\d+\.\d+ p99_ms=\d+ over_33ms=\d+ vsync=[01](?: gpu_ms=\d+\.\d+)?$"))
                {
                    if (performance.Count >= 12) performance.Dequeue();
                    performance.Enqueue(time.ToString("0.0", Inv) + "  " + data);
                }
                else if (data.Length <= 160 && Regex.IsMatch(data, @"^(?:card_operation=\d+ result=-?\d+|read_kind=[123] requested_bytes=\d+ received_bytes=\d+|lighting=\d+ traced=\d+ no_geometry=\d+ target=\d+x\d+ occlusion=\d+x\d+ depth=\d+)$"))
                {
                    if (data.StartsWith("read_kind="))
                    {
                        var readKind = data[10] switch { '1' => "garage", '2' => "retail save", _ => "Spec II save" };
                        Note(readKind + " read " + fields[2].Split('=')[1] + " of " + fields[1].Split('=')[1] + " bytes");
                    }
                    else Note(data);
                }
                else if (Regex.IsMatch(data, @"^camera_kind=-?\d{1,2}$"))
                {
                    runtime["camera_kind"] = data[12..];
                    Note(data);
                }
                else if (Regex.IsMatch(data, @"^retail_write_bytes=\d+$")) Note(data);
                else if (Regex.IsMatch(data, @"^(?:revision=[0-9a-f]{7,40}|cpu_threads=\d+ ram_gb=\d+ wine=[01]|vendor=\d+ model=\d+ vram_mb=\d+|refresh_hz=\d+|disc_variant=[0-4]|card_source=(?:default|override|fallback|selected)|retail_data_size_ok=(?:-1|0|1) retail_garage_size_ok=(?:-1|0|1)|import_kind=[0-5]|specii_files=\d+|(?:ztune|rygar)_active=[01]|gpu_failure=[A-F0-9]{8}|mods=\d+ overrides=\d+ additions=\d+ conflicts=\d+|card_error=-?\d+ retail_data=[01] retail_garage=[01] specii_data=[01] specii_garage=[01]|interpolation_allowed=[01] uncapped_physics=[01])$"))
                    foreach (var field in fields)
                    {
                        var pair = field.Split('=');
                        runtime[pair[0]] = pair[1];
                    }
                continue;
            }
            if (msg.StartsWith("gt4pc ") && Regex.IsMatch(msg, @"^gt4pc [0-9]+\.[0-9]+\.[0-9]+$")) game = msg[6..];
            else if (msg.StartsWith("settings: profile ") && msg.Split(' ')[2] is "original" or "original_hd" or "enhanced")
                runtime["profile"] = msg.Split(' ')[2];
            else if (msg.StartsWith("Z-tune: ") && msg.EndsWith(" is off") && Evo.Contains(msg.Split(' ')[1])) evoOff.Add(msg.Split(' ')[1]);
            else if (msg.StartsWith("rygar: Rygar Edition is on"))
            {
                runtime["rygar_active"] = "1";
                if (msg.Split(", without ") is [_, var off]) rygarOff.UnionWith(off.Split(", ").Where(Rygar.Contains));
            }
            else if (msg.StartsWith("Spec II image: not there;")) runtime["specii_cache"] = "1";
            else if (msg.StartsWith("settings: the old renderer")) Note("legacy renderer overrides native effects and MSAA");
            else if (msg.StartsWith("settings: screen-space lighting,")) Note("unfinished graphics features disabled by build");
            else if (msg.StartsWith("sslight: ray-traced shadows ready")) runtime["dxr"] = "ready";
            else if (msg.StartsWith("sslight: ray-traced shadows unavailable")) runtime["dxr"] = "fallback";
            else if (msg.StartsWith("sslight: ray tracing PSO failed") || msg.StartsWith("sslight: ray tracing root signature failed")) runtime["dxr"] = "failed";
            else if (msg.StartsWith("gs renderer: the shader cache is unreadable")) Note("shader cache unreadable");
            else if (msg.StartsWith("gs renderer: shader cache NOT written")) Note("shader cache write failed");
            else if (msg.StartsWith("gs renderer: ") && msg.Contains("failed (")) Note("renderer failure");
            else if (race.Count > 0 && Regex.Match(msg, @"^rygar: weather of [a-zA-Z0-9_]+: kind \d+, seed ([a-f0-9]{8}), (\d{1,2})/(\d{1,2}), \d+ rows; at the start (\d\d:\d\d), ") is { Success: true } weather)
            {
                race["weatherSeed"] = Convert.ToInt32(weather.Groups[1].Value, 16);
                race["weatherDay"] = int.Parse(weather.Groups[2].Value, Inv);
                race["weatherMonth"] = int.Parse(weather.Groups[3].Value, Inv);
                Note("weather start " + weather.Groups[4].Value);
            }
            else if (msg.StartsWith("rygar: weather: the course's painted shadows are taken away")) Note("painted shadows removed");
            else if (msg.StartsWith("rygar: weather: the course's painted shadows are back")) Note("painted shadows restored");
            else if (msg.StartsWith("chase camera: on (")) Note("chase camera on");
            else if (msg.StartsWith("chase camera: off (")) Note("chase camera off");
            else if (msg.StartsWith("pad: XInput controller ")) Note(msg.Contains("disconnected") ? "XInput disconnected" : "XInput connected");
            else if (msg == "wheel: no wheel connected") runtime["wheel"] = "absent";
            else if (msg.StartsWith("presenter: WARP,")) runtime["renderer_device"] = "software";
            else if (msg.StartsWith("presenter: drawing on ")) runtime["renderer_device"] = "D3D12";
            else if (Regex.Match(msg, @"^event: race: loading: course ([a-zA-Z0-9_]{1,48}), event ([a-zA-Z0-9_]{1,64}), ([0-9]{1,2}) cars$") is { Success: true } load)
            {
                race.Clear();
                race["course"] = load.Groups[1].Value;
                race["event"] = load.Groups[2].Value;
                race["cars"] = int.Parse(load.Groups[3].Value, Inv);
                Note($"load {race["course"]} {race["event"]} grid={race["cars"]}");
            }
            else if (Regex.Match(msg, @"^event: race: (starts|starts \(B-Spec\)|replay): \d+ cars: ([a-zA-Z0-9_]{1,32})(?: |$)") is { Success: true } start)
            {
                race["phase"] = start.Groups[1].Value;
                race["firstCar"] = start.Groups[2].Value;
                Note($"{race["phase"]} first={race["firstCar"]}");
            }
            else if (msg is "event: race: over" or "event: mode: menu" or "event: mode: single_race" or "event: mode: replay") Note(msg[7..]);
            else if (msg is "event: page: LoadRoot" or "event: page: MovieRoot" or "event: page: TopRoot" or "event: page: EntryRoot" or
                    "event: page: HomeRoot" or "event: page: MapRoot" or "event: page: SaveRoot" or "event: page: AfterRoot")
            {
                Note(msg[7..]);
                if (msg.EndsWith("EntryRoot")) runtime["driver_entry_shown"] = "1";
            }
            else if (msg.StartsWith("audio: no output device")) runtime["audio"] = "unavailable";
            else if (msg.StartsWith("audio: WASAPI")) runtime["audio"] = "WASAPI";
            else if (msg.StartsWith("wheel: using '")) runtime["wheel"] = msg.Contains("with force feedback") ? "directinput_ffb" : "directinput";
            else if (msg.StartsWith("mc: write: ")) Note("card write failed");
            else if (msg.StartsWith("presenter: HDR10 on")) runtime["hdr_output"] = "HDR10";
            else if (msg.StartsWith("presenter: HDR:")) runtime["hdr_output"] = "SDR fallback";
            else if (msg.StartsWith("presenter: the GPU has finished nothing")) Note("GPU stalled");
            else if (msg.StartsWith("boot: the game has drawn almost nothing")) Note("no drawing for 10 seconds");
            else if (msg.StartsWith("boot: game thread ended") || msg.StartsWith("boot: stopping after")) exit = "ended";
            else if (msg.StartsWith("FATAL:")) exit = "fatal";
            else if (Regex.Match(msg, @"^crash: code (0x[A-F0-9]{8}) ") is { Success: true } code) exit = code.Groups[1].Value;
            else if (stack.Count < 24 && Regex.Match(msg, @"^crash: frame +\d+ (gt4pc(?:-specii)?\.exe\+[A-F0-9]{1,16})$", RegexOptions.IgnoreCase) is { Success: true } frame)
                stack.Add(frame.Groups[1].Value);
        }
        if (runtime.Remove("disc_variant", out var disc))
            runtime["disc"] = new[] { "unknown", "US 1.01", "US 1.00", "US", "Online / Spec II" }[int.Parse(disc, Inv)];
        if (runtime.Remove("import_kind", out var kind))
            runtime["import"] = new[] { "unknown", "save folder", "card folder", "ZIP", "PSU", "card image" }[int.Parse(kind, Inv)];
        var changes = requested.Where(p => settings.TryGetValue(p.Key, out var v) && v != p.Value).ToDictionary();
        return JsonSerializer.Serialize(new {
            schema = 2, game, launcher, edition = legacy ? "specii" : "retail", exit, lastSeconds = Math.Round(last, 2),
            race, requestedOverrides = changes, events, performance, stack, runtime,
            evoOff, rygarOff, rygarOptions = options, settings
        }, new JsonSerializerOptions { WriteIndented = true });
    }
}
