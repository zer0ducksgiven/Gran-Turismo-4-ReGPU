using Photino.NET;

namespace GT4Launcher;

/// <summary>
/// The launcher window: Photino showing wwwroot, on WebView2 on Windows and WebKitGTK on Linux (as the FM2 and PGR4
/// launchers). Pages come from the launcher's own scheme handler (no server, nothing on the network):
/// https://launcher.gt4/ on Windows, where WebView2 lets the handler take https, gt4://launcher/ on Linux, where
/// WebKitGTK keeps https to itself.
/// </summary>
public static class Web
{
    public static readonly string Base = OperatingSystem.IsWindows() ? "https://launcher.gt4/" : "gt4://launcher/"; // (WKWebView keeps https to itself too)

    /// <summary>Sizes are in page pixels. The launcher is per-monitor DPI aware, so Photino takes screen pixels:
    /// at 125% a 1440-wide window left the page 1150 wide and cropped the tabs. Scaled by the primary
    /// monitor's DPI and kept inside its work area.</summary>
    /// <summary>Started from Steam's Big Picture or on a Steam Deck's own screen: the launcher takes the whole screen there.</summary>
    public static bool BigPicture => new[] { "SteamDeck", "SteamTenfoot", "SteamGamepadUI" }.Any(v => Environment.GetEnvironmentVariable(v) == "1")
        || Environment.GetEnvironmentVariable("XDG_CURRENT_DESKTOP") == "gamescope" || Environment.GetEnvironmentVariable("GAMESCOPE_WAYLAND_DISPLAY") is { Length: > 0 };

    static bool Full => GameSettings.Load().LauncherWindow switch { "full" => true, "window" => false, _ => BigPicture };

    public static PhotinoWindow Create(string title, string page, int width, int height, int minWidth, int minHeight)
    {
        var (scale, workW, workH) = Screen();
        int Px(int v) => (int)Math.Ceiling(v * scale);
        width = Math.Min(Px(width), workW); height = Math.Min(Px(height), workH);
        minWidth = Math.Min(Px(minWidth), width); minHeight = Math.Min(Px(minHeight), height);
        var icon = Path.Combine(AppContext.BaseDirectory, OperatingSystem.IsWindows() ? "gt4.ico" : "wwwroot/icon.png");
        var w = new PhotinoWindow()
            .SetTitle(title)
            .SetSize(width, height)
            .SetMinSize(minWidth, minHeight)
            .SetUseOsDefaultSize(false)
            .Center()
            .SetLogVerbosity(0)
            .SetContextMenuEnabled(false)
            .SetDevToolsEnabled(System.Diagnostics.Debugger.IsAttached || Environment.GetEnvironmentVariable("GT4_LAUNCHER_DEVTOOLS") == "1")
            .SetTemporaryFilesPath(Path.Combine(Path.GetTempPath(), "GT4Launcher-webview"))
            .RegisterCustomSchemeHandler(OperatingSystem.IsWindows() ? "https" : "gt4", Serve);
        if (File.Exists(icon)) w.SetIconFile(icon);
        if (Full) w.SetFullScreen(true);
        // the menus' music starts with the window (WebView2 keeps sound back until the first click otherwise)
        if (OperatingSystem.IsWindows()) w.SetBrowserControlInitParameters("--autoplay-policy=no-user-gesture-required");
        w.Load(new Uri(Base + page));
        return w;
    }

    static (double Scale, int WorkW, int WorkH) Screen()
    {
        // (Linux: GTK sizes windows in its own scaled pixels already)
        if (!OperatingSystem.IsWindows()) return (1, int.MaxValue, int.MaxValue);
        try
        {
            var mon = MonitorFromPoint(default, 1 /* MONITOR_DEFAULTTOPRIMARY */);
            var info = new MonitorInfo { Size = System.Runtime.InteropServices.Marshal.SizeOf<MonitorInfo>() };
            if (!GetMonitorInfo(mon, ref info)) return (1, int.MaxValue, int.MaxValue);
            double scale = GetDpiForMonitor(mon, 0, out uint dpi, out _) == 0 && dpi >= 96 ? dpi / 96.0 : 1;
            return (scale, info.Work.R - info.Work.L, info.Work.B - info.Work.T);
        }
        catch { return (1, int.MaxValue, int.MaxValue); }
    }

    struct Pt { public int X, Y; }
    struct Rect { public int L, T, R, B; }
    struct MonitorInfo { public int Size; public Rect Monitor, Work; public uint Flags; }
    [System.Runtime.InteropServices.DllImport("user32.dll")] static extern IntPtr MonitorFromPoint(Pt pt, uint flags);
    [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool GetMonitorInfo(IntPtr mon, ref MonitorInfo info);
    [System.Runtime.InteropServices.DllImport("shcore.dll")] static extern int GetDpiForMonitor(IntPtr mon, int type, out uint dpiX, out uint dpiY);

    // GT4_LAUNCHER_TRACE=1: each page file asked for, in launcher.log (a window nobody can see)
    static readonly bool Trace = Environment.GetEnvironmentVariable("GT4_LAUNCHER_TRACE") == "1";
    /// <summary>The menu song made last (MenuMusic): kept in memory only, for the page to fetch.</summary>
    public static byte[]? Song;

    // Only the launcher's host: anything else gets nothing.
    static Stream? Serve(object sender, string scheme, string url, out string contentType)
    {
        contentType = "text/plain";
        if (Trace) LauncherLog.Note("serve: " + url);
        if (!url.StartsWith(Base, StringComparison.OrdinalIgnoreCase)) return null;
        var rel = Uri.UnescapeDataString(new Uri(url).AbsolutePath.TrimStart('/'));
        var root = Path.Combine(AppContext.BaseDirectory, "wwwroot");
        contentType = Path.GetExtension(rel).ToLowerInvariant() switch
        {
            ".html" => "text/html",
            ".js" => "text/javascript",
            ".css" => "text/css",
            ".png" => "image/png",
            ".jpg" or ".jpeg" => "image/jpeg",
            ".webp" => "image/webp",
            ".ico" => "image/x-icon",
            ".svg" => "image/svg+xml",
            ".woff2" => "font/woff2",
            ".wav" => "audio/wav",
            _ => "application/octet-stream",
        };
        if (rel == "song.wav") return Song is { } song ? new MemoryStream(song) : null;
        if (rel.StartsWith("disc/", StringComparison.Ordinal)) (root, rel) = (Garage.Cache, rel[5..]); // what was made from the player's disc
        if (rel.StartsWith("courses/", StringComparison.Ordinal)) (root, rel) = (Path.Combine(Paths.GameDir, "courses"), rel[8..]); // the campaign creator's course photos
        var full = Path.GetFullPath(Path.Combine(root, rel));
        if (!full.StartsWith(Path.GetFullPath(root) + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase) || !File.Exists(full)) return null;
        try { return contentType == "text/html" ? Stamped(full, root) : File.OpenRead(full); } catch { return null; }
    }

    // Scripts and stylesheets named by their file's time ("app.js?v=<ticks>"): WebView2 caches them and the handler
    // can't send headers, so an updated launcher would otherwise keep running the old app.js.
    static Stream Stamped(string page, string root)
    {
        var html = System.Text.RegularExpressions.Regex.Replace(File.ReadAllText(page), @"(src|href)=""([\w./-]+\.(?:js|css))""", m =>
        {
            var file = Path.Combine(root, m.Groups[2].Value);
            return File.Exists(file) ? $"{m.Groups[1].Value}=\"{m.Groups[2].Value}?v={File.GetLastWriteTimeUtc(file).Ticks}\"" : m.Value;
        });
        return new MemoryStream(System.Text.Encoding.UTF8.GetBytes(html));
    }
}
