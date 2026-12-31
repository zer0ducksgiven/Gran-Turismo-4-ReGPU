namespace GT4Launcher;

/// <summary>
/// A patch zip unpacked by hand into the launcher folder instead of the install folder above it: gt4pc.exe is then in
/// both. The launcher used to take the nearer one for the install, so it showed that game's version as its own, and
/// every update went to launcher\launcher while the old launcher stayed (players on 0.10.2 and 0.10.3, whose update
/// button was dead, never got the launcher that fixes it). The install is the folder above (Paths.FindExe); what the
/// player made in the misplaced one meanwhile is moved there when the launcher starts.
/// </summary>
public static class Misplaced
{
    static string Here => Path.TrimEndingDirectorySeparator(Path.GetFullPath(AppContext.BaseDirectory));

    /// <summary>The install above, when this launcher is in its launcher folder and a second gt4pc.exe is beside the launcher.</summary>
    public static string? InstallAbove()
    {
        if (!string.Equals(Path.GetFileName(Here), "launcher", StringComparison.OrdinalIgnoreCase)) return null;
        var above = Path.GetDirectoryName(Here);
        return above is not null && File.Exists(Path.Combine(Here, "gt4pc.exe")) && File.Exists(Path.Combine(above, "gt4pc.exe")) ? above : null;
    }

    // the player's own things beside gt4pc.exe; the cards and gt4.ini are below
    static readonly string[] Folders = ["mods", "mods_off", "mods_known", "textures", "music", "midi", "mp3", "events", "patches", "paints", "specii", "campaign_saves"];
    static readonly string[] Files = ["cameras.ini", "wheel_bindings.ini", "mods_options.ini", "specii_cars.bin"];

    /// <summary>Moves the player's things up and takes the misplaced game away. Nothing of the player's is deleted or
    /// written over: of two files with one name the misplaced one stays where it is, of two cards both are kept. False:
    /// that game is still running. A step that fails is tried again at the next start (gt4pc.exe goes last).</summary>
    public static bool Mend()
    {
        if (InstallAbove() is not { } to || !string.Equals(Path.GetFullPath(Paths.GameDir), to, StringComparison.OrdinalIgnoreCase)) return true;
        Game.EndHelpers(Here);
        if (Game.RunningAt(Here, to)) return false;
        try
        {
            LauncherLog.Note($"install: a second game in {Here} (a patch unpacked there): moving its saves and settings to {to}");
            Cards(Path.Combine(Here, "memcard"), Path.Combine(to, "memcard"));
            // the settings in use until now
            var ini = Path.Combine(Here, "gt4.ini");
            if (File.Exists(ini))
            {
                var old = Path.Combine(to, "gt4.ini");
                if (File.Exists(old)) File.Move(old, Free(Path.Combine(to, "gt4.before"), ".ini"));
                File.Move(ini, old);
            }
            foreach (var d in Folders) Merge(Path.Combine(Here, d), Path.Combine(to, d));
            foreach (var f in Files) MoveFile(Path.Combine(Here, f), Path.Combine(to, f));
            // the patch's own launcher, which cannot start (a patch has no .NET runtime), then its game
            var second = Path.Combine(Here, "launcher");
            if (File.Exists(Path.Combine(second, "GT4Launcher.dll")) && !File.Exists(Path.Combine(second, "coreclr.dll"))) Directory.Delete(second, true);
            File.Delete(Path.Combine(Here, "gt4pc.exe"));
            LauncherLog.Note("install: done");
        }
        catch (Exception e) { LauncherLog.Note($"install: {e.GetType().Name}: {e.Message}"); }
        return true;
    }

    static void Cards(string from, string to)
    {
        if (!Directory.Exists(from)) return;
        Directory.CreateDirectory(to);
        foreach (var d in Directory.GetDirectories(from))
        {
            var name = Path.GetFileName(d);
            var target = Path.Combine(to, name);
            if (string.Equals(name, "backups", StringComparison.OrdinalIgnoreCase)) { Merge(d, target); continue; }
            bool empty = !Directory.EnumerateFiles(d, "*", SearchOption.AllDirectories).Any();
            if (Directory.Exists(target))
            {
                if (empty) continue; // nothing on it: the install's own card keeps its name
                // the card played lately keeps the name gt4.ini has; the other one stays, under a new name
                var other = Saves.FreeName(name + " older");
                Directory.Move(target, Path.Combine(to, other));
                LauncherLog.Note($"install: the memory card {name} there before is now called {other}");
            }
            Directory.Move(d, target);
            LauncherLog.Note($"install: memory card {name} moved");
        }
        foreach (var f in Directory.GetFiles(from)) MoveFile(f, Path.Combine(to, Path.GetFileName(f)));
    }

    static void Merge(string from, string to)
    {
        if (!Directory.Exists(from)) return;
        foreach (var f in Directory.GetFiles(from, "*", SearchOption.AllDirectories)) MoveFile(f, Path.Combine(to, Path.GetRelativePath(from, f)));
    }

    static void MoveFile(string from, string to)
    {
        if (!File.Exists(from) || File.Exists(to)) return;
        Directory.CreateDirectory(Path.GetDirectoryName(to)!);
        File.Move(from, to);
    }

    static string Free(string stem, string ext)
    {
        var f = stem + ext;
        for (int i = 2; File.Exists(f); i++) f = $"{stem}{i}{ext}";
        return f;
    }
}
