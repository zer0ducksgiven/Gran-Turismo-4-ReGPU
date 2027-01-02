// Installing, setting and removing mods with switches of their own (Mods.cs, ModSwitches.cs), in a game folder made for it.
// The disc's list of files, which the game gives, is a short one here.
using System.IO.Compression;
using System.Reflection;
using GT4Launcher;

static class ModTests
{
    static string _dir = "", _game = "";
    static string Words(IEnumerable<string> w) => string.Join(", ", w);

    static string Folder(string name, params (string Path, string Text)[] files)
    {
        var dir = Path.Combine(_dir, "made", name);
        foreach (var (path, text) in files)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(Path.Combine(dir, path))!);
            File.WriteAllText(Path.Combine(dir, path), text);
        }
        return dir;
    }
    static string Zip(string name, params (string Path, string Text)[] files)
    {
        var file = Path.Combine(_dir, name + ".zip");
        using var zip = ZipFile.Open(file, ZipArchiveMode.Create);
        foreach (var (path, text) in files)
        {
            using var w = new StreamWriter(zip.CreateEntry(path).Open());
            w.Write(text);
        }
        return file;
    }
    /// <summary>Installs it, replacing what is there; what was asked, or what was said.</summary>
    static string Add(string path)
    {
        Mods.Begin([path], Directory.Exists(path));
        var asked = "";
        while (true)
        {
            var r = Mods.Continue().GetAwaiter().GetResult();
            if (r.GetType().GetProperty("ask")?.GetValue(r) is not { } ask) return asked + Words(Mods.Reports.SelectMany(x => x.Warnings).Distinct());
            var kind = (string)ask.GetType().GetProperty("kind")!.GetValue(ask)!;
            asked += kind + "; ";
            Mods.Answer(kind, "", "yes");
        }
    }
    static string Files(string mod) => Words(new DirectoryInfo(Path.Combine(_game, "mods", mod)).EnumerateFiles("*", SearchOption.AllDirectories)
        .Select(f => Path.GetRelativePath(Path.Combine(_game, "mods", mod), f.FullName).Replace('\\', '/')).Order(StringComparer.Ordinal));
    static Mods.Mod Mod(string name) => ((IEnumerable<Mods.Mod>)Mods.State().GetType().GetProperty("mods")!.GetValue(Mods.State())!).First(m => m.Name == name);
    static string Set(string name) => Mod(name).Switches is not { } s ? "none" : Words(s.Features.Select(f => $"{f.Key} {(f.On ? "on" : "off")}").Concat(s.Options.Select(o => $"{o.Key} {o.Value}")));
    static string Fails(Action what)
    {
        try { what(); return ""; }
        catch (Exception x) when (x is ArgumentException or InvalidDataException) { return x.Message; }
    }

    public static void Run(string sample, Action<object, object, string> same)
    {
        _dir = Directory.CreateTempSubdirectory("gt4mods").FullName;
        _game = Path.Combine(_dir, "game");
        Directory.CreateDirectory(_game);
        var exe = Path.Combine(_game, "gt4pc.exe");
        var disc = Path.Combine(_dir, "gt4.iso");
        File.WriteAllText(exe, "");
        File.WriteAllText(disc, "");
        File.WriteAllText(Path.Combine(_game, "gt4.ini"), $"disc = {disc}\n");
        Environment.SetEnvironmentVariable("GT4_LAUNCHER_EXE", exe);
        same(_game, Paths.GameDir, "the game's folder");
        var all = new[] { "projects/slide/US/rtext.rt2", "projects/home/US/rtext.rt2", "race/a.bin", "sound/b.ins" }.ToDictionary(p => p, StringComparer.OrdinalIgnoreCase);
        typeof(Mods).GetField("_volume", BindingFlags.NonPublic | BindingFlags.Static)!.SetValue(null, (ValueTuple<string, Dictionary<string, string>, ILookup<string, string>>?)
            (disc + "|" + File.GetLastWriteTimeUtc(disc).Ticks, all, all.Values.ToLookup(p => p[(p.LastIndexOf('/') + 1)..])));
        var choices = Path.Combine(_game, "mods_options.ini");
        const string Name = "Longer Sundays";

        // the sample mod (docs/sample-mod): installed as a folder, set, updated from a zip, removed
        same("", Add(sample), "the sample mod: nothing odd");
        same("events/sunday_finale.ini, events/sunday_sprint.ini, laps.ini, mod.ini, readme.txt", Files(Name), "its files");
        same("laps on, events on, bonus 150%", Set(Name), "as its author made it");
        same(0, Mod(Name).Files, "none of the disc's files is changed");
        same(false, File.Exists(choices), "nothing chosen");
        Mods.Choose(Name, new Dictionary<string, bool> { ["events"] = false }, new Dictionary<string, string> { ["bonus"] = "200%" });
        same("laps on, events off, bonus 200%", Set(Name), "chosen");
        same("[longer sundays]|off = events|option.bonus = 200%", string.Join("|", File.ReadAllLines(choices).Where(l => l.Length > 0 && l[0] != '#')), "what is kept");
        same("Longer Sundays has no switch cups. It has: laps, events.", Fails(() => Mods.Choose(Name, new Dictionary<string, bool> { ["cups"] = false }, new Dictionary<string, string>())), "a switch it has not");
        same("bonus can't be 170%. Its choices: 100%, 150%, 200%.", Fails(() => Mods.Choose(Name, new Dictionary<string, bool>(), new Dictionary<string, string> { ["bonus"] = "170%" })), "a choice it has not");

        var zip = Path.Combine(_dir, "update.zip");
        ZipFile.CreateFromDirectory(sample, zip, CompressionLevel.Fastest, includeBaseDirectory: true);
        same("replace; ", Add(zip), "an update asks first");
        same("laps on, events off, bonus 200%", Set(Name), "an update leaves the player's choices");
        Mods.Set(Name, false);
        same("laps on, events off, bonus 200%", Set(Name), "so does switching it off");
        Mods.Set(Name, true);
        Mods.Choose(Name, new Dictionary<string, bool> { ["events"] = true, ["laps"] = false }, new Dictionary<string, string>());
        same("laps off, events on, bonus 200%", Set(Name), "one at a time");

        // another beside it, that it can't be used with, and that has a feature that is off
        var shorter = Folder("shorter", ("mod.ini", "name = Shorter Sundays\nformat = 2\n[feature:a]\npatches = a.ini\n[feature:b]\ndefault = off\npatches = more\n"), ("a.ini", "[event:am_sunday]\nlaps = 1\n"), ("more/b.ini", "x"), ("more/note.pdf", "x"), ("b.txt", "x"));
        same("", Add(shorter), "the other one");
        same("a.ini, b.txt, mod.ini, more/b.ini", Files("Shorter Sundays"), "its files");
        same(Name, Words(Mod("Shorter Sundays").Clashes.Select(c => c.Title)), "they clash");
        same("Shorter Sundays", Words(Mod(Name).Clashes.Select(c => c.Title)), "both ways");
        Mods.Set(Name, false);
        same("", Words(Mod("Shorter Sundays").Clashes.Select(c => c.Title)), "not when the other is off");
        Mods.Choose("Shorter Sundays", new Dictionary<string, bool> { ["b"] = true }, new Dictionary<string, string>());
        same("a on, b on", Set("Shorter Sundays"), "one that is off as made");
        Mods.Defaults("Shorter Sundays");
        same("a on, b off", Set("Shorter Sundays"), "back to its author's");
        Mods.Remove(Name);
        same(false, Directory.Exists(Path.Combine(_game, "mods_off", Name)) || Directory.Exists(Path.Combine(_game, "mods", Name)), "removed");
        same(false, File.Exists(choices), "and what was chosen with it");

        // with files of the disc's in the same mod, a folder of its own named as one of the disc's, and two features for one
        same("", Add(Zip("both", ("Both/mod.ini", "name = Both\nformat = 2\n[feature:r]\npatches = race\n[feature:s]\nevents = race\n"), ("Both/race/x.ini", "[event]\n"), ("Both/projects/slide/US/rtext.rt2", "text"))), "one that does both");
        same("mod.ini, projects/slide/US/rtext.rt2, race/x.ini", Files("Both"), "its files");
        same(1, Mod("Both").Files, "one of them the disc's");

        // several in one zip
        same("", Add(Zip("three", ("one/mod.ini", "name = One\nformat = 2\n[feature:a]\npatches = a.ini"), ("one/a.ini", "x"), ("two/mod.ini", "name = Two\nformat = 2\n[feature:a]\npatches = a.ini"), ("two/a.ini", "x"), ("readme.txt", "x"))), "two in a zip");
        same("a.ini, mod.ini | a.ini, mod.ini", Files("One") + " | " + Files("Two"), "each in its folder");

        // what can't work is said
        same("mod.ini: [feature:a] names a.ini, which isn't in the mod.", Add(Zip("hole", ("mod.ini", "name = Hole\nformat = 2\n[feature:a]\npatches = a.ini\n[feature:b]\npatches = b.ini"), ("b.ini", "x"))), "a file that isn't there");
        same("mod.ini: [feature:a] patches = ../../gt4.ini is not a path in the mod's folder., mod.ini: [feature:a] has no patches and no events: left out.",
            Add(Zip("out", ("mod.ini", "name = Out\nformat = 2\n[feature:a]\npatches = ../../gt4.ini\n[feature:b]\npatches = b.ini"), ("b.ini", "x"), ("../../gt4.ini", "x"))), "one out of its folder");
        same($"disc = {disc}\n", File.ReadAllText(Path.Combine(_game, "gt4.ini")), "which wrote nothing there");
        same("It was made for a newer version of the port: its switches and options are left out.", Add(Zip("new", ("mod.ini", "name = New\nformat = 9\n[feature:a]\npatches = a.ini"), ("a.ini", "x"), ("sound/b.ins", "x"))), "of a newer version");
        same("none", Set("New"), "which has none here");
        same(true, Fails(() => Add(Zip("old", ("mod.ini", "name = Old"), ("events/x.ini", "[event]")))).Contains("Its events need switches"), "events without format = 2 stay out");

        // a car mod with events, with switches for them and without
        var car = ("cars/my_car.ini", "[car]\nlabel = my_car\n");
        same("", Add(Zip("car", ("My Car/mod.ini", "name = My Car\nformat = 2\n[feature:cup]\nevents = events"), ("My Car/" + car.Item1, car.Item2), ("My Car/events/my.ini", "[event]"))), "a car and its cup");
        same("cars/my_car.ini, events/my.ini, mod.ini", Files("My Car"), "its files");
        same("cup on", Set("My Car"), "its switch");
        same(true, Add(Zip("car2", ("Its Car/mod.ini", "name = Its Car"), ("Its Car/" + car.Item1, car.Item2), ("Its Car/events/my.ini", "[event]"))).Contains("are left out"), "a car whose cup has no switch");
        same("cars/my_car.ini, mod.ini", Files("Its Car"), "without it");

        // a track
        var track = ("courses/my_track.ini", "[course]\nname = My Track\n[parts]\nroad = models/t.course\nscenery = models/t.course\n");
        same("", Add(Zip("track", ("My Track/mod.ini", "name = My Track"), ("My Track/" + track.Item1, track.Item2), ("My Track/models/t.course", "x"), ("My Track/models/t.course.ad", "x"))), "a track");
        same("courses/my_track.ini, mod.ini, models/t.course, models/t.course.ad", Files("My Track"), "its files");
        same("course My Track", Words(Mod("My Track").Adds.Select(a => a.Kind + " " + a.Name)), "what it adds");
        same("courses/my_track.ini names models/t.course, which isn't in the mod.", Add(Zip("track2", ("No Track/mod.ini", "name = No Track"), ("No Track/" + track.Item1, track.Item2))), "a track without its file");
        var film = (track.Item1, track.Item2 + "[menu]\nlogo = images/l.png\nfilm = movies/t.mpg\n");
        same("", Add(Zip("track3", ("Film Track/mod.ini", "name = Film Track"), ("Film Track/" + film.Item1, film.Item2), ("Film Track/models/t.course", "x"), ("Film Track/images/l.png", "x"), ("Film Track/movies/t.mpg", "x"))), "a track with a film");
        same("courses/my_track.ini, images/l.png, mod.ini, models/t.course, movies/t.mpg", Files("Film Track"), "its film and logo stay");
        Directory.Delete(_dir, true);
    }
}
