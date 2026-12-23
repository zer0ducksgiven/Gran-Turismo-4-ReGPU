using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

namespace GT4Launcher;

/// <summary>
/// The game controllers on Linux, for the page: WebKitGTK is often built without the Gamepad API that WebView2 has, so
/// the kernel's own events are read (/dev/input/event*, those the desktop lets a player open). The page gets what the
/// Gamepad API would give it: { id, name, vendor, axes, buttons } with the standard order of buttons.
/// </summary>
public sealed class Pads(Action<object> tell) : IDisposable
{
    // evdev's codes in the standard gamepad's order: A B X Y, LB RB, LT RT, View Menu, the sticks' clicks, the D-pad, the logo
    static readonly int[] Buttons = [0x130, 0x131, 0x133, 0x134, 0x136, 0x137, 0x138, 0x139, 0x13a, 0x13b, 0x13d, 0x13e, 0x220, 0x221, 0x222, 0x223, 0x13c];
    static readonly int[] Sticks = [0, 1, 3, 4]; // ABS_X, Y, RX, RY
    const int KeyEvent = 1, AbsEvent = 3;

    sealed class Pad(string path, string name, int vendor, int product, FileStream file, Dictionary<int, (int Lo, int Hi)> range)
    {
        public readonly string Path = path, Name = name;
        public readonly int Vendor = vendor, Product = product;
        public readonly FileStream File = file;
        public readonly double[] Axes = new double[4], Pressed = new double[17];
        public readonly Dictionary<int, (int Lo, int Hi)> Range = range;
        public bool Gone;
    }

    readonly List<Pad> _pads = [];
    readonly object _gate = new();
    readonly SemaphoreSlim _go = new(0, 1); // something changed
    CancellationTokenSource? _stop;
    bool _changed;
    /// <summary>The sticks to half a hundredth, for the screen that shows them; otherwise only as finely as moving about needs, so that a stick at rest says nothing.</summary>
    public bool Fine;

    public void Start()
    {
        if (!Platform.Linux || _stop is not null) return;
        _stop = new();
        var stop = _stop.Token;
        _ = Task.Run(async () =>
        {
            // told at once, and again no sooner than a screen could show it; every two seconds controllers may have come or gone
            for (long looked = 0; !stop.IsCancellationRequested;)
            {
                if (looked == 0 || Environment.TickCount64 - looked > 2000) { Look(stop); looked = Environment.TickCount64; }
                object? now = null;
                lock (_gate)
                    if (_changed)
                    {
                        _changed = false;
                        now = _pads.Select(p => new { id = p.Path, name = p.Name, vendor = p.Vendor, product = p.Product, axes = p.Axes.ToArray(), buttons = p.Pressed.ToArray() }).ToArray();
                    }
                try
                {
                    if (now is not null) { tell(now); await Task.Delay(6, stop); }
                    await _go.WaitAsync(2000, stop);
                }
                catch (OperationCanceledException) { }
            }
        }, stop);
    }

    public void Dispose()
    {
        _stop?.Cancel();
        lock (_gate) { foreach (var p in _pads) p.File.Dispose(); _pads.Clear(); }
    }

    /// <summary>The controllers in /proc/bus/input/devices: those with a south button and a stick, by the event file each has.</summary>
    public static List<(string Path, string Name, int Vendor, int Product)> List(string devices)
    {
        var found = new List<(string, string, int, int)>();
        foreach (var block in devices.Replace("\r", "").Split("\n\n"))
        {
            string One(string pattern) => Regex.Match(block, pattern, RegexOptions.Multiline).Groups[1].Value;
            if (One(@"^H: Handlers=.*\b(event\d+)\b") is not { Length: > 0 } ev || !Bit(One(@"^B: KEY=(.*)$"), 0x130) || !Bit(One(@"^B: ABS=(.*)$"), 0) || Bit(One(@"^B: KEY=(.*)$"), 0x145)) continue; // (0x145: a drawing tablet's or a touchpad's)
            int Hex(string s) => int.TryParse(s, System.Globalization.NumberStyles.HexNumber, null, out var v) ? v : 0;
            found.Add(("/dev/input/" + ev, One("^N: Name=\"(.*)\"$"), Hex(One(@"^I:.*Vendor=(\w+)")), Hex(One(@"^I:.*Product=(\w+)"))));
        }
        return found;

        // the kernel's bitmaps: 64-bit words in hex, the highest first
        static bool Bit(string words, int bit)
        {
            var w = words.Split(' ', StringSplitOptions.RemoveEmptyEntries);
            int at = w.Length - 1 - bit / 64;
            return at >= 0 && ulong.TryParse(w[at], System.Globalization.NumberStyles.HexNumber, null, out var v) && (v >> (bit % 64) & 1) != 0;
        }
    }

    void Look(CancellationToken stop)
    {
        string text;
        try { text = File.ReadAllText("/proc/bus/input/devices"); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { return; }
        var there = List(text);
        // (a test's: a pipe that says what a controller's event file would)
        if (Environment.GetEnvironmentVariable("GT4_LAUNCHER_PAD") is { Length: > 0 } test) there = [(test, "Test controller", 0x045e, 0)];
        lock (_gate)
        {
            foreach (var p in _pads.Where(p => p.Gone || there.All(t => t.Path != p.Path)).ToList()) { p.File.Dispose(); _pads.Remove(p); _changed = true; }
            foreach (var t in there.Where(t => _pads.All(p => p.Path != t.Path)))
                try
                {
                    var f = new FileStream(t.Path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite, 0);
                    var range = new Dictionary<int, (int, int)>();
                    foreach (var a in new[] { 0, 1, 2, 3, 4, 5, 9, 10, 16, 17 })
                    {
                        var info = new int[6];
                        if (ioctl(f.SafeFileHandle.DangerousGetHandle().ToInt32(), 0x80184540u + (uint)a, info) >= 0 && info[2] > info[1]) range[a] = (info[1], info[2]);
                    }
                    var pad = new Pad(t.Path, t.Name, t.Vendor, t.Product, f, range);
                    _pads.Add(pad);
                    _changed = true;
                    new Thread(() => Read(pad, stop)) { IsBackground = true, Name = "pad" }.Start();
                }
                catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
        }
    }

    void Read(Pad p, CancellationToken stop)
    {
        var b = new byte[24]; // struct input_event: two 64-bit times, type, code, value
        try
        {
            while (!stop.IsCancellationRequested)
            {
                p.File.ReadExactly(b);
                int type = BitConverter.ToUInt16(b, 16), code = BitConverter.ToUInt16(b, 18), value = BitConverter.ToInt32(b, 20);
                lock (_gate)
                    if (Take(p, type, code, value, Fine ? 200 : 20))
                    {
                        _changed = true;
                        if (_go.CurrentCount == 0) _go.Release();
                    }
            }
        }
        catch (Exception e) when (e is IOException or ObjectDisposedException or UnauthorizedAccessException) { }
        p.Gone = true;
    }

    /// <summary>One event of the kernel's into the controller's state: whether that changed anything.</summary>
    static bool Take(Pad p, int type, int code, int value, int steps)
    {
        static bool Set(double[] of, int n, double v) { if (of[n] == v) return false; of[n] = v; return true; }
        if (type == KeyEvent)
        {
            int n = Array.IndexOf(Buttons, code);
            if (n is 2 or 3 && p.Vendor == 0x054c) n = 5 - n; // (the kernel names a PlayStation's by where they are: triangle is north, 0x133)
            return n >= 0 && Set(p.Pressed, n, value != 0 ? 1 : 0);
        }
        if (type != AbsEvent) return false;
        var (lo, hi) = p.Range.TryGetValue(code, out var r) ? r : (-32768, 32767);
        double share = (value - (double)lo) / (hi - lo);
        if (Array.IndexOf(Sticks, code) is >= 0 and var s) return Set(p.Axes, s, Math.Round((share * 2 - 1) * steps) / steps);
        return code switch
        {
            2 or 10 => Set(p.Pressed, 6, Math.Round(share * 20) / 20),
            5 or 9 => Set(p.Pressed, 7, Math.Round(share * 20) / 20),
            16 => Set(p.Pressed, 14, value < 0 ? 1 : 0) | Set(p.Pressed, 15, value > 0 ? 1 : 0),
            17 => Set(p.Pressed, 12, value < 0 ? 1 : 0) | Set(p.Pressed, 13, value > 0 ? 1 : 0),
            _ => false,
        };
    }

    [DllImport("libc", SetLastError = true)]
    static extern int ioctl(int fd, nuint request, [Out] int[] info);
}
