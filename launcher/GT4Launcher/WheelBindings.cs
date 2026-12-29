using System.Diagnostics;
using System.Text;
using System.Text.RegularExpressions;

namespace GT4Launcher;

/// <summary>
/// wheel_bindings.ini beside gt4pc.exe, read by the game when it opens the wheel (src/host/wheel.cpp; Spec II
/// reads the same file): for each control the inputs that drive it, "&lt;device&gt;/&lt;input&gt;" joined by commas.
/// A device is named by its USB vendor and product in hex ("046dc24f", "#1" after it for a second of the same
/// kind) or "keyboard"; an input is an axis (a0..a7: X Y Z, X/Y/Z rotation, two sliders; "-" after it reversed),
/// a button (b12), a hat direction (h0u, h0d, h0l, h0r) or a key (k&lt;virtual key&gt;). Controls left out keep
/// the game's defaults (the gt4.ini axes and the wheel's own buttons); the clutch has none, and binding one turns
/// the game's clutch simulation on (src/host/wheel.cpp). As the PGR4 and FM2 launchers' bindings.
/// </summary>
public static class WheelBindings
{
    public static readonly string[] Targets =
    [
        "steer", "steerleft", "steerright", "throttle", "brake", "clutch", "handbrake",
        "gear1", "gear2", "gear3", "gear4", "gear5", "gear6", "gear7", "gearr",
        "cross", "square", "circle", "triangle", "start", "select", "l1", "r1", "l2", "r2", "l3", "r3", "shiftdown", "shiftup",
        "up", "down", "left", "right",
    ];

    static string File => Path.Combine(Paths.GameDir, "wheel_bindings.ini");

    /// <summary>Control to its inputs, and the names remembered for the devices.</summary>
    public static (Dictionary<string, List<string>> Map, Dictionary<string, string> Names) Load()
    {
        var map = Targets.ToDictionary(t => t, _ => new List<string>());
        var names = new Dictionary<string, string>();
        if (!System.IO.File.Exists(File)) return (map, names);
        foreach (var raw in System.IO.File.ReadAllLines(File))
        {
            var line = raw.Trim();
            // "# device <id> <name>": the name a device had when bound (the page shows it while it's unplugged)
            if (line.StartsWith("# device "))
            {
                var parts = line[9..].Split(' ', 2);
                if (parts.Length == 2) names[parts[0]] = parts[1];
                continue;
            }
            if (line.Length == 0 || line[0] is '#' or ';') continue;
            int eq = line.IndexOf('=');
            if (eq < 0) continue;
            if (!map.TryGetValue(line[..eq].Trim().ToLowerInvariant(), out var list)) continue;
            list.AddRange(line[(eq + 1)..].Split(',').Select(s => s.Trim().ToLowerInvariant()).Where(Valid));
        }
        return (map, names);
    }

    /// <summary>An input as the game reads it (src/host/wheel.cpp ParseSource).</summary>
    public static bool Valid(string s)
    {
        int slash = s.IndexOf('/');
        if (slash <= 0 || slash + 2 > s.Length) return false;
        var dev = s[..slash];
        var keyboard = dev == "keyboard";
        if (!keyboard && !System.Text.RegularExpressions.Regex.IsMatch(dev, "^[0-9a-f]{8}(#[0-9]+)?$")) return false;
        var rest = s[(slash + 2)..];
        return s[slash + 1] switch
        {
            'a' => !keyboard && int.TryParse(rest.EndsWith('-') ? rest[..^1] : rest, out var a) && a is >= 0 and < 8,
            'b' => !keyboard && int.TryParse(rest, out var b) && b is >= 0 and < 128,
            'h' => !keyboard && rest.Length == 2 && "udlr".Contains(rest[1]) && rest[0] is >= '0' and <= '3',
            'k' => keyboard && int.TryParse(rest, out var vk) && vk is > 0 and < 256,
            _ => false,
        };
    }

    public static void Save(Dictionary<string, List<string>> map, Dictionary<string, string> names)
    {
        var sb = new StringBuilder();
        sb.Append("# Gran Turismo 4 wheel bindings: the launcher's Controls page writes this file (Spec II uses it too).\n");
        sb.Append("# <control> = <device>/<input>, ... (a5 axis, a0- reversed, b12 button, h0u hat up, keyboard/k72 a key). Missing: the default.\n");
        var used = map.Values.SelectMany(l => l).Where(Valid).Select(s => s[..s.IndexOf('/')]).Where(d => d != "keyboard").Distinct();
        foreach (var d in used)
            if (names.TryGetValue(d, out var n) && !string.IsNullOrWhiteSpace(n))
                sb.Append($"# device {d} {n.Replace('\n', ' ').Replace('\r', ' ').Trim()}\n");
        foreach (var t in Targets)
            if (map.TryGetValue(t, out var list) && list.Any(Valid))
                sb.Append($"{t}={string.Join(",", list.Where(Valid).Distinct())}\n");
        System.IO.File.WriteAllText(File, sb.ToString());
    }
    public static bool HasDeviceBindings() => Load().Map.Values.Any(l => l.Any(s => !s.StartsWith("keyboard/", StringComparison.Ordinal)));
}

/// <summary>
/// The wheel's live inputs: gt4pc.exe --wheel-watch writes every device's axes, buttons and hats as JSON lines
/// (and the device list every couple of seconds), read with the game's own DirectInput code, so the devices carry
/// the names the bindings use. Runs while the launcher is open (stopped when the game starts).
/// </summary>
public sealed class WheelWatch(Action<string> line)
{
    Process? _p;
    readonly object _gate = new();

    /// <summary>The watch's process (Game.Running leaves it out: it is no game).</summary>
    public static int Pid { get; private set; }

    /// <summary>Whether to start --wheel-watch automatically for launcher navigation outside the wheel pages.</summary>
    public static bool ShouldStart()
    {
        if (Platform.Mac || !System.IO.File.Exists(Paths.Exe)) return false;
        if (!Platform.Linux) return true;
        if (WheelBindings.HasDeviceBindings()) return true;
        var wheel = GameSettings.Load().Wheel;
        if (!string.IsNullOrWhiteSpace(wheel) && !wheel.Equals("auto", StringComparison.OrdinalIgnoreCase)
            && !wheel.Equals("off", StringComparison.OrdinalIgnoreCase) && !wheel.Equals("none", StringComparison.OrdinalIgnoreCase))
            return true;
        return LinuxHasWheel();
    }

    /// <summary>Linux: whether /proc/bus/input/devices lists a wheel or non-gamepad joystick (so pad-only installs don't spawn Proton).</summary>
    public static bool LinuxHasWheel(string? devices = null)
    {
        if (devices is null)
            try { devices = System.IO.File.ReadAllText("/proc/bus/input/devices"); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { return false; }
        foreach (var block in devices.Replace("\r", "").Split("\n\n"))
        {
            string One(string pattern) => Regex.Match(block, pattern, RegexOptions.Multiline).Groups[1].Value;
            var handlers = One(@"^H: Handlers=(.*)$");
            if (!Regex.IsMatch(handlers, @"\bevent\d+\b")) continue;
            var key = One(@"^B: KEY=(.*)$");
            if (string.IsNullOrWhiteSpace(key) || Bit(key, 0x145)) continue; // (0x145: tablet/touchpad)
            if (Bit(key, 0x120)) return true; // BTN_TRIGGER / BTN_JOYSTICK: wheels and flight/sim joysticks
            if (Regex.IsMatch(handlers, @"\bjs\d+\b") && Bit(One(@"^B: ABS=(.*)$"), 0) && !Bit(key, 0x130)) return true;
        }
        return false;

        static bool Bit(string words, int bit)
        {
            var w = words.Split(' ', StringSplitOptions.RemoveEmptyEntries);
            int at = w.Length - 1 - bit / 64;
            return at >= 0 && ulong.TryParse(w[at], System.Globalization.NumberStyles.HexNumber, null, out var v) && (v >> (bit % 64) & 1) != 0;
        }
    }

    public void Start()
    {
        lock (_gate)
        {
            if (_p is { HasExited: false }) return;
            if (!File.Exists(Paths.Exe)) throw new InvalidOperationException("gt4pc.exe is missing from this install.");
            var dir = Path.Combine(Path.GetTempPath(), "gt4pc-wheel");
            Directory.CreateDirectory(dir);
            // the player's gt4.log stays as it was; Linux: Proton's own lines go to standard output too (not JSON: skipped)
            var psi = Game.Command(Paths.Exe, ["--wheel-watch"], new() { ["GT4_LOG_DIR"] = Platform.WinePath(dir) }, output: null);
            psi.RedirectStandardOutput = true;
            psi.StandardOutputEncoding = Encoding.UTF8;
            var p = new Process { StartInfo = psi, EnableRaisingEvents = true };
            p.OutputDataReceived += (_, e) => { if (!string.IsNullOrEmpty(e.Data)) line(e.Data); };
            p.Start();
            p.BeginOutputReadLine();
            _p = p;
            Pid = p.Id;
        }
    }

    public void Stop()
    {
        lock (_gate)
        {
            if (_p is null) return;
            // gone before the pid is forgotten: Game.Running would otherwise count the dying watch as the game
            try { if (!_p.HasExited) { _p.Kill(entireProcessTree: true); _p.WaitForExit(3000); } } catch { }
            Game.EndStray("--wheel-watch");
            _p.Dispose();
            _p = null;
            Pid = 0;
        }
    }
}
