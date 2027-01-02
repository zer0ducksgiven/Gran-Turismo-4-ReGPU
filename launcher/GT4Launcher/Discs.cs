namespace GT4Launcher;

/// <summary>The disc images on this computer that could be Gran Turismo 4's, for the first start: the folders where games
/// and downloads usually are, a few levels down and for a few seconds at most. Only names, sizes and each image's own
/// serial are read.</summary>
public static class Discs
{
    public const string Wanted = "SCUS_973.28";
    public const string Europe = "SCES_517.19";
    static readonly Dictionary<string, string> Others = new()
    {
        [Europe] = "European", ["SCPS_170.01"] = "Japanese", ["SCKA_300.01"] = "Korean", ["SCAJ_300.06"] = "Asian", ["SCAJ_300.07"] = "Asian", ["SCAJ_300.08"] = "Asian",
    };
    const string Online = "SCUS_974.36"; // the public beta of GT4 Online; Spec II and other mods are made on it

    public sealed record Found(string Path, string Name, string Folder, long Bytes, bool Good, string Note);

    /// <summary>What an image is: good, or why it isn't. One that can't be looked into here (.chd) is taken at its word.</summary>
    public static Found Look(string path)
    {
        var f = new FileInfo(path);
        var folder = System.IO.Path.GetDirectoryName(path) ?? "";
        var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        if (home.Length > 1 && folder.StartsWith(home, StringComparison.OrdinalIgnoreCase)) folder = folder[home.Length..].Trim('/', '\\');
        var (good, note) = DiscSound.Identify(path) is not { } d ? (Game.IsDiscImage(path), Game.IsDiscImage(path) ? "Not checked" : "Not a disc image")
            : d.Serial == Wanted ? (true, d.Version.Length > 0 ? $"USA {d.Version}" : "USA")
            : (false, d.Serial == Online ? "GT4 Online or a mod" : Others.TryGetValue(d.Serial, out var where) ? $"{where} version" : "Another game");
        return new(path, f.Name, folder, f.Length, good, note);
    }

    /// <summary>Why this image can't be played, or null.</summary>
    public static string? Problem(string path) =>
        path.Contains('#') ? "The game can't read a path with # in it: move or rename the image."
        : !Game.IsDiscImage(path) ? $"{System.IO.Path.GetFileName(path)} isn't a PS2 DVD image (an .iso of the disc, or a .chd)."
        : DiscSound.Identify(path) is { } d && d.Serial != Wanted ? (d.Serial == Online ? "This is GT4 Online or a mod made from it (Spec II, for example)" : Others.TryGetValue(d.Serial, out var where) ? $"This is the {where} disc" : "This is another game")
            + $", {d.Serial.Replace("_", "-").Replace(".", "")}. The game needs the American Gran Turismo 4, SCUS-97328."
        : null;

    /// <summary>Why the European disc's music can't be read from this image, or null. The game reads it as it is, so not from a .chd.</summary>
    public static string? EuropeProblem(string path) =>
        path.Contains('#') ? "The game can't read a path with # in it: move or rename the image."
        : DiscSound.Identify(path) is not { } d ? $"{System.IO.Path.GetFileName(path)} can't be read as a PS2 disc image. It has to be an .iso (not a .chd)."
        : d.Serial != Europe ? $"{(d.Serial == Wanted ? "This is the American disc" : Others.TryGetValue(d.Serial, out var where) ? $"This is the {where} disc" : "This is another game")}, {d.Serial.Replace("_", "-").Replace(".", "")}. The European music comes from the European Gran Turismo 4, SCES-51719."
        : null;

    public static List<Found> Find(double seconds = 4)
    {
        string At(Environment.SpecialFolder f) => Environment.GetFolderPath(f);
        var home = At(Environment.SpecialFolder.UserProfile);
        var roots = new List<(string Dir, int Deep)>
        {
            (Paths.Root, 1), (Paths.GameDir, 1), (System.IO.Path.GetDirectoryName(Paths.Root) ?? "", 2), (System.IO.Path.Combine(home, "Downloads"), 3), (System.IO.Path.Combine(home, "Games"), 4),
            (At(Environment.SpecialFolder.DesktopDirectory), 2), (At(Environment.SpecialFolder.MyDocuments), 3), (At(Environment.SpecialFolder.MyVideos), 1), (home, 2),
            (System.IO.Path.Combine(home, "Emulation"), 4), (System.IO.Path.Combine(home, ".config/PCSX2"), 2), (System.IO.Path.Combine(home, ".var/app/net.pcsx2.PCSX2"), 4),
        };
        // (macOS asks the player's leave for each of Desktop, Documents, Downloads and other drives: only where no question
        // comes up is searched there, and Choose… does the rest)
        if (Platform.Mac)
            roots = [(Paths.Root, 1), (Paths.GameDir, 1), (System.IO.Path.GetDirectoryName(Paths.Root) ?? "", 1), (home, 1), (System.IO.Path.Combine(home, "Games"), 4),
                (System.IO.Path.Combine(home, "Emulation"), 4), (System.IO.Path.Combine(home, "Library/Application Support/PCSX2"), 2)];
        else
            foreach (var d in Drives()) roots.Add((d, 3));
        var end = DateTime.UtcNow.AddSeconds(seconds);
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var files = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var (dir, deep) in roots) if (dir.Length > 0) Walk(dir, deep);
        // and last, for as long as there is time, any folder of the player's own, the nearest first
        var next = new Queue<(string Dir, int Deep)>([(home, 5)]);
        while (!Platform.Mac && next.TryDequeue(out var at) && DateTime.UtcNow < end)
        {
            Walk(at.Dir, 1);
            if (at.Deep > 1) foreach (var d in Inside(at.Dir)) next.Enqueue((d, at.Deep - 1));
        }
        return [.. files.Select(Look).Where(f => f.Good && f.Note != "Not checked" || Named(f.Name)).OrderByDescending(f => f.Good && f.Note != "Not checked").ThenByDescending(f => f.Good).ThenBy(f => f.Name).Take(20)];

        static bool Named(string n) => n.Contains("turismo", StringComparison.OrdinalIgnoreCase) || n.Contains("gt4", StringComparison.OrdinalIgnoreCase) || n.Contains("97328", StringComparison.Ordinal);
        void Walk(string dir, int deep)
        {
            if (DateTime.UtcNow > end || !Directory.Exists(dir)) return;
            if (!seen.Add(dir + "|" + deep)) return;
            try
            {
                foreach (var f in new DirectoryInfo(dir).EnumerateFiles())
                    if (f.Extension.ToLowerInvariant() is ".iso" or ".chd" or ".bin" or ".img" && f.Length > 256L << 20) files.Add(f.FullName);
            }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException or System.Security.SecurityException) { }
            if (deep > 1) foreach (var d in Inside(dir)) Walk(d, deep - 1);
        }
        static List<string> Inside(string dir)
        {
            try
            {
                return [.. new DirectoryInfo(dir).EnumerateDirectories().Where(d => (d.Attributes & (FileAttributes.ReparsePoint | FileAttributes.System)) == 0 && (!d.Name.StartsWith('.') || dir.Contains("PCSX2"))
                    && d.Name is not ("Windows" or "node_modules" or "steamapps" or "proc" or "sys")).Select(d => d.FullName)];
            }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException or System.Security.SecurityException) { return []; }
        }
    }

    static IEnumerable<string> Drives()
    {
        DriveInfo[] all;
        try { all = DriveInfo.GetDrives(); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { yield break; }
        foreach (var d in all)
        {
            bool use;
            try { use = d.IsReady && d.DriveType is DriveType.Fixed or DriveType.Removable && (!Platform.Linux || new[] { "/run/media/", "/media/", "/mnt/", "/var/mnt/" }.Any(p => d.Name.StartsWith(p, StringComparison.Ordinal))); }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException) { use = false; }
            if (use) yield return d.Name;
        }
    }
}
