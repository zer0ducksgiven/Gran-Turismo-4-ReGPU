namespace GT4Launcher;

internal static class Program
{
    public const string Title = "Gran Turismo 4 ReGPU";

    [STAThread]
    static int Main(string[] args)
    {
        // a patch unpacked into the launcher folder: back to one install (Misplaced.cs)
        if (!Misplaced.Mend())
        {
            Platform.Error(Title, "The game is still running. Close it, then open the launcher again: the launcher has to move your saves and settings to the right folder first.");
            return 1;
        }
        // mods <command>: the mods, for scripts and AI agents (ModsCli.cs)
        if (args.Length > 0 && args[0] == "mods") return ModsCli.Run(args[1..]);
        // --apply <patch.zip>: install a downloaded patch (as the Updates tab does) and report how it went
        int apply = Array.IndexOf(args, "--apply");
        if (apply >= 0 && apply + 1 < args.Length)
        {
            var log = Path.Combine(Path.GetTempPath(), "GT4Launcher-apply.log");
            try
            {
                if (Game.Running) throw new InvalidOperationException("Close the game first.");
                Game.EndHelpers(); // an open launcher's campaign editor would lock gt4pc.exe
                var r = Updater.Apply(Path.GetFullPath(args[apply + 1]), deleteZip: false);
                File.WriteAllText(log, $"ok: {r.Files} files, launcher changed: {r.LauncherChanged}");
                return 0;
            }
            catch (Exception ex) { File.WriteAllText(log, "error: " + ex.Message); return 1; }
        }
        // --gt2-music <GT2 image>: make the GT2 music pack (as Sound does) and report how it went
        int music = Array.IndexOf(args, "--gt2-music");
        if (music >= 0 && music + 1 < args.Length)
        {
            var log = Path.Combine(Path.GetTempPath(), "GT4Launcher-gt2-music.log");
            try { Gt2Music.Install(Path.GetFullPath(args[music + 1])); File.WriteAllText(log, "ok"); return 0; }
            catch (Exception ex) { File.WriteAllText(log, "error: " + ex.Message + (ex.InnerException is { } why ? "\n" + why : "")); return 1; }
        }
        // --garage: make the garage's picture of the card played, as the window does (GT4_GARAGE_KEEP=<folder>: the game's whole pages too)
        if (args.Contains(Garage.Mark))
        {
            try { var made = Garage.Make(Console.WriteLine).GetAwaiter().GetResult(); Console.WriteLine(made ? "made" : "nothing to do"); return 0; }
            catch (Exception ex) { Console.Error.WriteLine(ex); return 1; }
        }
        // --menu-music <folder>: the menus' sounds and songs of the picked disc, as files
        int menu = Array.IndexOf(args, "--menu-music");
        if (menu >= 0 && menu + 1 < args.Length)
        {
            var disc = GameSettings.Load().Disc;
            var to = Directory.CreateDirectory(args[menu + 1]).FullName;
            foreach (var (n, wav) in DiscSound.All(disc)) File.WriteAllBytes(Path.Combine(to, n + ".wav"), wav);
            for (int i = 0; i < MenuMusic.Tracks.Length; i++) File.WriteAllBytes(Path.Combine(to, $"{MenuMusic.Tracks[i].Name}.wav"), MenuMusic.Render(disc, i));
            Console.WriteLine(MenuMusic.Artist(disc));
            return 0;
        }
        // --play: start the game with the saved settings, without the window (shortcuts, tests)
        if (args.Contains("--play"))
        {
            try { Game.Launch().GetAwaiter().GetResult(); return 0; }
            catch (Exception ex) { Platform.Error(Title, ex.Message); return 1; }
        }
        // one window: starting the launcher again brings the open one forward
        using var single = new Mutex(true, "GT4ReGPU.Launcher", out bool first);
        // After an update the old launcher starts this one and only then closes: wait for it a moment.
        if (!first)
            try { first = single.WaitOne(TimeSpan.FromSeconds(5)); }
            catch (AbandonedMutexException) { first = true; }
        if (!first)
        {
            if (OperatingSystem.IsWindows())
                foreach (var p in System.Diagnostics.Process.GetProcessesByName("GT4Launcher"))
                    if (p.Id != Environment.ProcessId && p.MainWindowHandle != IntPtr.Zero) SetForegroundWindow(p.MainWindowHandle);
            return 0;
        }
        Game.EndHelpers(); // left by a launcher that crashed, or by one up to 0.10.5
        Updater.CleanUp();
        try { if (GameSettings.ResetOnce(new(System.Text.Json.JsonSerializerDefaults.Web))) LauncherLog.Note("settings: reset to the preset's (the file as it was: gt4.ini.before-reset)"); }
        catch (Exception x) { LauncherLog.Note($"settings: could not be reset: {x.GetType().Name}: {x.Message}"); } // (tried again at the next start; the game leaves the options out itself)
        if (Platform.Linux) Platform.PageOnTheProcessor();
        if (Platform.Linux) Platform.DesktopEntry();
        // macOS: an app run from its quarantined download is moved somewhere random first, away from the game
        if (Platform.Translocated)
        {
            Platform.Error(Title, "macOS is running the launcher from a temporary copy, so it can't find the game beside it. " +
                "In Terminal, type this with a space after it, drag the whole GT4-ReGPU-Mac folder onto the window and press Return:\n\nxattr -dr com.apple.quarantine\n\nThen open the launcher again. README-MAC.md in the folder has the steps.");
            return 1;
        }
        LauncherLog.Note($"launcher: {Environment.OSVersion}, game {Paths.Exe}");
        Photino.NET.PhotinoWindow window;
        // GT4_LAUNCHER_TAB=graphics/lighting: open on that page (screenshots, tests)
        var tab = Environment.GetEnvironmentVariable("GT4_LAUNCHER_TAB");
        try { window = Web.Create(Title, "index.html" + (string.IsNullOrEmpty(tab) ? "" : "#" + Uri.EscapeDataString(tab).Replace("%26", "&").Replace("%2F", "/")), 1280, 720, 960, 540); }
        catch (Exception ex)
        {
            Platform.Error(Title, (Platform.Mac ? "The launcher's window couldn't open."
                : Platform.Linux ? "The launcher needs WebKitGTK (libwebkit2gtk-4.1) and GTK 3."
                : "The launcher needs Microsoft Edge WebView2 (part of Windows 11; a free download for Windows 10).") + "\n\n" + ex.Message);
            return 1;
        }
        _ = new Bridge(window);
        window.WaitForClose();
        // closed by its X: a garage picture or the wheel's inputs may still be running (Exit has stopped them already)
        var garage = Garage.Stop();
        Campaigns.Stop();
        Game.EndHelpers();
        try { garage.Wait(TimeSpan.FromSeconds(3)); } catch { } // (its copy of the save, in the temp folder)
        return 0;
    }

    [System.Runtime.InteropServices.DllImport("user32.dll")]
    static extern bool SetForegroundWindow(IntPtr hWnd);
}
