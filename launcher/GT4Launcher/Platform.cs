using System.Diagnostics;
using System.Runtime.InteropServices;

namespace GT4Launcher;

/// <summary>What differs between Windows, Linux and macOS outside the window: opening folders, files and links, message
/// boxes before there is a window, the desktop entry. On Linux the game itself runs through Proton or Wine (Game.Command),
/// as in the FM2 launcher; on macOS it is a native program (gt4pc, no .exe) started directly, as on Windows.</summary>
public static class Platform
{
    public static bool Linux => OperatingSystem.IsLinux();
    public static bool Mac => OperatingSystem.IsMacOS();

    /// <summary>Linux: Wayland takes a window's icon from the .desktop file named by the app id, not from the window,
    /// so name the app before GTK starts and keep a .desktop file for it (with the icon) in the user's applications.
    /// GT4_DESKTOP_EXEC, when set, is what the entry runs instead of this launcher: a source build's script
    /// (linux/build.sh run) that builds what changed before it starts the launcher, so the menu never starts an old game.</summary>
    public static void DesktopEntry()
    {
        const string id = "gt4-regpu-launcher";
        try { g_set_prgname(id); } catch (Exception) { return; }
        try
        {
            var dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".local", "share", "applications");
            var exe = Environment.ProcessPath ?? Path.Combine(AppContext.BaseDirectory, "GT4Launcher");
            var run = Environment.GetEnvironmentVariable("GT4_DESKTOP_EXEC") is { Length: > 0 } set ? set : $"\"{exe}\"";
            var text = "[Desktop Entry]\nType=Application\nName=Gran Turismo 4 ReGPU\n" +
                $"Exec={run}\nIcon={Path.Combine(AppContext.BaseDirectory, "wwwroot", "icon.png")}\n" +
                $"StartupWMClass={id}\nCategories=Game;\nTerminal=false\n";
            var file = Path.Combine(dir, id + ".desktop");
            if (File.Exists(file) && File.ReadAllText(file) == text) return;
            Directory.CreateDirectory(dir);
            File.WriteAllText(file, text);
        }
        catch (Exception) { }
    }

    [DllImport("libglib-2.0.so.0")]
    static extern void g_set_prgname(string name);

    /// <summary>This launcher once more (after an update). On a Mac through its .app, as Finder starts it.</summary>
    public static void StartLauncher()
    {
        if (Mac && Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..")).TrimEnd('/') is var app && app.EndsWith(".app", StringComparison.OrdinalIgnoreCase))
            Start("open", "-n", app);
        else Process.Start(Environment.ProcessPath!);
    }

    /// <summary>What the page's process (WebKitGTK) is started with. One that is set already stays as it is.</summary>
    public static readonly (string Name, string Value)[] PageVariables =
    [
        // Its DMA-BUF renderer fails on some Wayland setups (Gdk "Error 71 (Protocol error)", FM2 issue 16).
        ("WEBKIT_DISABLE_DMABUF_RENDERER", "1"),
        // Without a working GPU path (WSL, some NVIDIA drivers) its compositing leaves the window blank: the pages
        // are plain enough to draw without it.
        ("WEBKIT_DISABLE_COMPOSITING_MODE", "1"),
        // The header's turning icon (WebGL) was still drawn on the graphics card and read back every frame, which
        // hung AMD's driver and reset the card, with the desktop on it. Mesa's software renderer draws it instead,
        // and the processor the rest: the page never opens the graphics card.
        ("LIBGL_ALWAYS_SOFTWARE", "1"),
        ("WEBKIT_SKIA_ENABLE_CPU_RENDERING", "1"),
    ];

    /// <summary>Linux: the page is drawn without the graphics card (before the window is made).</summary>
    public static void PageOnTheProcessor()
    {
        // .NET keeps its own copy of the variables, taken when they are first listed, and starts programs with that
        // copy. Taken now, the game and the browser don't get these; the page's process does, from setenv.
        _ = Environment.GetEnvironmentVariables();
        foreach (var (name, value) in PageVariables)
            if (Environment.GetEnvironmentVariable(name) is null) setenv(name, value, 0);
    }

    [DllImport("libc")]
    static extern int setenv(string name, string value, int overwrite);

    /// <summary>A folder in Explorer, or the desktop's file manager.</summary>
    public static void OpenFolder(string path)
    {
        if (Mac) Start("open", path);
        else if (Linux) Start("xdg-open", path);
        else Process.Start("explorer.exe", $"\"{path}\"");
    }

    /// <summary>A file in the program that opens its kind (gt4.log: a text editor).</summary>
    public static void OpenFile(string path)
    {
        if (Mac) Start("open", path);
        else if (Linux) Start("xdg-open", path);
        else Process.Start(new ProcessStartInfo(path) { UseShellExecute = true });
    }

    public static void OpenUrl(string url)
    {
        if (Mac) Start("open", url);
        else if (Linux) Start("xdg-open", url);
        else Process.Start(new ProcessStartInfo(url) { UseShellExecute = true });
    }

    /// <summary>An error before (or without) a window: --play from a shortcut, no web view.</summary>
    public static void Error(string title, string text)
    {
        if (OperatingSystem.IsWindows()) { MessageBoxW(IntPtr.Zero, text, title, 0x10); return; }
        Console.Error.WriteLine($"{title}: {text}");
        if (Mac)
        {
            // osascript's alert (the text as arguments, not inside the script)
            try { Start("osascript", "-e", "on run a", "-e", "display alert (item 1 of a) message (item 2 of a) as critical", "-e", "end run", title, text)?.WaitForExit(); } catch { }
            return;
        }
        try { Start("zenity", "--error", "--no-markup", "--title", title, "--text", text)?.WaitForExit(); } catch { }
    }

    /// <summary>What a file or folder name can't hold for the game (a Windows program under Wine): Windows' own list,
    /// which on Linux .NET cuts down to '/' and NUL. (Kept on macOS too: memory card names travel between systems.)</summary>
    public static readonly char[] BadNameChars =
        [.. Enumerable.Range(0, 32).Select(c => (char)c), '"', '<', '>', '|', ':', '*', '?', '\\', '/'];

    /// <summary>A unix path as the Windows game (under Wine) opens it: Z: is the whole file system in every prefix.</summary>
    public static string WinePath(string path) => Linux && path.StartsWith('/') ? "Z:" + path.Replace('/', '\\') : path;

    /// <summary>A path the Windows game wrote or was given (Z:\home\...) as this side opens it.</summary>
    public static string HostPath(string path) =>
        Linux && path.Length > 2 && (path[0] is 'Z' or 'z') && path[1] == ':' ? path[2..].Replace('\\', '/') : path;

    /// <summary>macOS runs an unsigned app from a downloaded zip from a random read-only copy (App Translocation)
    /// until its quarantine is cleared: the game beside it can't be found from there.</summary>
    public static bool Translocated => Mac && AppContext.BaseDirectory.Contains("/AppTranslocation/", StringComparison.Ordinal);

    /// <summary>What a program of the system prints. What it complains of (xrandr does under Wayland, each time) isn't
    /// the player's business: it is read and dropped, or it would show in the launcher's own terminal.</summary>
    public static string Said(string file, params string[] args)
    {
        using var p = Process.Start(new ProcessStartInfo(file, args) { RedirectStandardOutput = true, RedirectStandardError = true, UseShellExecute = false })!;
        p.ErrorDataReceived += (_, _) => { };
        p.BeginErrorReadLine();
        var said = p.StandardOutput.ReadToEnd();
        p.WaitForExit(2000);
        return said;
    }

    static Process? Start(string file, params string[] args)
    {
        var psi = new ProcessStartInfo(file) { UseShellExecute = false };
        foreach (var a in args) psi.ArgumentList.Add(a);
        try { return Process.Start(psi); }
        catch (System.ComponentModel.Win32Exception) when (file == "xdg-open")
        {
            throw new InvalidOperationException("Opening it needs xdg-open (the xdg-utils package).");
        }
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    static extern int MessageBoxW(IntPtr hwnd, string text, string caption, uint type);
}
