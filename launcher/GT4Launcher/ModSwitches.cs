using System.Text;

namespace GT4Launcher;

/// <summary>
/// A mod's own switches and options (docs/MODS.md, "Switches and options"): what its mod.ini says of them, and what the
/// player chose, which is kept in mods_options.ini beside gt4.ini so that an update of the mod leaves it. The game reads
/// both by the same rules: src/hal/mod_switches.h.
/// </summary>
public static class ModSwitches
{
    public const int Newest = 2;
    public sealed record Feature(string Key, string Name, string About, bool Normal, string Patches, string Events);
    public sealed record Option(string Key, string Name, string About, string Feature, string[] Choices, int Normal);
    public sealed record Says(string Name, int Format, Feature[] Features, Option[] Options, string[] Conflicts, string[] Odd)
    {
        /// <summary>Whether this file of the mod is one a feature names, or in a folder it names.</summary>
        public bool Uses(string path) => Features.SelectMany(f => new[] { f.Patches, f.Events }).Any(p => p.Length > 0 &&
            (path.Equals(p, StringComparison.OrdinalIgnoreCase) || (path.EndsWith(".ini", StringComparison.OrdinalIgnoreCase) && path.LastIndexOf('/') == p.Length && path.StartsWith(p + "/", StringComparison.OrdinalIgnoreCase))));
    }
    /// <summary>For the page: a mod's features and options with what the player has them at.</summary>
    public sealed record Shown(ShownFeature[] Features, ShownOption[] Options);
    public sealed record ShownFeature(string Key, string Name, string About, bool Normal, bool On);
    public sealed record ShownOption(string Key, string Name, string About, string Feature, string[] Choices, int Normal, string Value);

    static readonly Says None = new("", 1, [], [], [], []);

    // ---- mod.ini

    public static Says Read(string text)
    {
        var sections = Sections("[mod]\n" + text.TrimStart('\uFEFF'));
        string name = "";
        int format = 1;
        foreach (var (_, keys) in sections.Where(s => s.Name == "mod"))
        {
            if (keys.TryGetValue("name", out var n)) name = n;
            if (keys.TryGetValue("format", out var f)) int.TryParse(f, out format);
        }
        if (format < 2) return None with { Name = name };
        if (format > Newest) return None with { Name = name, Format = format, Odd = ["It was made for a newer version of the port: its switches and options are left out."] };
        var features = new List<Feature>();
        var options = new List<Option>();
        var conflicts = new List<string>();
        var odd = new List<string>();
        foreach (var (section, keys) in sections)
        {
            string Get(string key) => keys.GetValueOrDefault(key, "");
            int colon = section.IndexOf(':');
            var kind = (colon < 0 ? section : section[..colon]).Trim();
            var key = colon < 0 ? "" : section[(colon + 1)..].Trim();
            if (kind == "conflicts") conflicts.AddRange(List(Get("mods")));
            if (kind is not ("feature" or "option")) continue;
            void Odd(string why) => odd.Add($"mod.ini: [{section}] {why}.");
            if (key.Length is 0 or > 40 || key.Any(c => c is not (>= 'a' and <= 'z' or >= '0' and <= '9' or '_' or '-'))) { Odd("needs a key of letters, digits, - and _ after the colon: left out"); continue; }
            if (kind == "feature" ? features.Any(f => f.Key == key) : options.Any(o => o.Key == key)) { Odd("is there twice: the first is used"); continue; }
            if (kind == "feature")
            {
                string At(string word)
                {
                    var path = Path(Get(word));
                    if (path.Length == 0 && Get(word).Length > 0) Odd($"{word} = {Get(word)} is not a path in the mod's folder");
                    return path;
                }
                var feature = new Feature(key, Short(Get("name"), key), Get("about"), Get("default").ToLowerInvariant() is not ("off" or "no" or "0" or "false"), At("patches"), At("events"));
                if (feature.Patches.Length + feature.Events.Length == 0) Odd("has no patches and no events: left out");
                else features.Add(feature);
            }
            else
            {
                var choices = List(Get("choices"));
                if (choices.Length == 0) { Odd("has no choices: left out"); continue; }
                int normal = Get("default") is { Length: > 0 } word ? Array.IndexOf(choices, word) : 0;
                if (normal < 0) Odd($"default = {Get("default")} is not one of its choices: {choices[0]} is used");
                options.Add(new Option(key, Short(Get("name"), key), Get("about"), Lower(Get("feature")), choices, Math.Max(0, normal)));
            }
        }
        foreach (var o in options.Where(o => features.All(f => f.Key != o.Feature)))
            odd.Add($"mod.ini: [option:{o.Key}] {(o.Feature.Length == 0 ? "names no feature" : $"is for the feature {o.Feature}, which isn't there")}: left out.");
        return new Says(name, format, [.. features], [.. options.Where(o => features.Any(f => f.Key == o.Feature))], [.. conflicts], [.. odd]);
    }

    static string Short(string s, string none) => s.Length == 0 ? none : s.Length > 80 ? s[..80] : s;
    static string Lower(string s) => string.Concat(s.Select(c => c is >= 'A' and <= 'Z' ? (char)(c + 32) : c));
    static string[] List(string s) => [.. s.Split(',').Select(Trim).Where(w => w.Length > 0)];
    static string Trim(string s) => s.Trim(' ', '\t', '\r', '\n', '"');

    /// <summary>A path a mod may name: inside its own folder. "" when it is none.</summary>
    static string Path(string path)
    {
        path = path.Replace('\\', '/').TrimEnd('/');
        return path.Split('/').Any(p => p.Trim('.', ' ').Length == 0 || p.IndexOfAny([':', '*', '?', '"', '<', '>', '|']) >= 0) ? "" : path;
    }

    static List<(string Name, Dictionary<string, string> Keys)> Sections(string ini)
    {
        var all = new List<(string Name, Dictionary<string, string> Keys)>();
        foreach (var raw in ini.Split('\n'))
        {
            var line = raw.IndexOf(';') is >= 0 and int note ? raw[..note] : raw;
            line = Trim(line);
            if (line.Length == 0 || line[0] == '#') continue;
            if (line[0] == '[') all.Add((Lower(Trim(line.IndexOf(']') is > 0 and int end ? line[1..end] : line[1..])), []));
            else if (line.IndexOf('=') is >= 0 and int eq && all.Count > 0) all[^1].Keys[Lower(Trim(line[..eq]))] = Trim(line[(eq + 1)..]);
        }
        return all;
    }

    // ---- an installed mod

    public static Says Of(string dir)
    {
        var file = System.IO.Path.Combine(dir, "mod.ini");
        try { if (File.Exists(file) && new FileInfo(file).Length < 256 << 10) return Read(File.ReadAllText(file)); }
        catch (Exception x) when (x is IOException or UnauthorizedAccessException) { }
        return None;
    }

    public static Shown? Show(string folder, Says says)
    {
        if (says.Features.Length == 0) return null;
        var keys = Chosen(folder);
        var on = List(Lower(keys.GetValueOrDefault("on", "")));
        var off = List(Lower(keys.GetValueOrDefault("off", "")));
        return new Shown(
            [.. says.Features.Select(f => new ShownFeature(f.Key, f.Name, f.About, f.Normal, (f.Normal || on.Contains(f.Key)) && !off.Contains(f.Key)))],
            [.. says.Options.Select(o => new ShownOption(o.Key, o.Name, o.About, o.Feature, o.Choices, o.Normal, keys.GetValueOrDefault("option." + o.Key, "") is { } v && o.Choices.Contains(v) ? v : o.Choices[o.Normal]))]);
    }

    /// <summary>Whether two mods are said not to go together, by one of them.</summary>
    public static bool Clash(string folderA, Says a, string folderB, Says b)
    {
        static bool Names(Says from, string folder, Says to) => from.Conflicts.Any(c => Lower(c) == Lower(to.Name) || Lower(c) == Lower(folder));
        return Names(a, folderB, b) || Names(b, folderA, a);
    }

    // ---- the player's choices

    static string Choices => System.IO.Path.Combine(System.IO.Path.GetDirectoryName(Paths.SettingsFile)!, "mods_options.ini");
    static string Section(string folder) => Trim(string.Concat(Lower(folder).Select(c => c is ']' or '[' or ';' or '"' ? '_' : c)));
    static List<(string Name, Dictionary<string, string> Keys)> All() => File.Exists(Choices) ? Sections(File.ReadAllText(Choices)) : [];
    static Dictionary<string, string> Chosen(string folder) => All().LastOrDefault(s => s.Name == Section(folder)).Keys ?? [];

    /// <summary>The features and options given, set for this mod; the others stay. Only what isn't as the mod has it is kept.</summary>
    public static void Set(string folder, Says says, IReadOnlyDictionary<string, bool> features, IReadOnlyDictionary<string, string> options)
    {
        if (Show(folder, says) is not { } now) throw new ArgumentException($"{folder} has no switches or options.");
        foreach (var key in features.Keys)
            if (says.Features.All(f => f.Key != key)) throw new ArgumentException($"{folder} has no switch {key}. It has: {string.Join(", ", says.Features.Select(f => f.Key))}.");
        foreach (var (key, word) in options)
            if (says.Options.FirstOrDefault(o => o.Key == key) is not { } o) throw new ArgumentException($"{folder} has no option {key}.{(says.Options.Length > 0 ? $" It has: {string.Join(", ", says.Options.Select(x => x.Key))}." : "")}");
            else if (!o.Choices.Contains(word)) throw new ArgumentException($"{key} can't be {word}. Its choices: {string.Join(", ", o.Choices)}.");
        var set = now.Features.Select(f => (f.Key, f.Normal, On: features.TryGetValue(f.Key, out var on) ? on : f.On)).Where(f => f.On != f.Normal).ToArray();
        var keys = new Dictionary<string, string>();
        if (set.Any(f => f.On)) keys["on"] = string.Join(", ", set.Where(f => f.On).Select(f => f.Key));
        if (set.Any(f => !f.On)) keys["off"] = string.Join(", ", set.Where(f => !f.On).Select(f => f.Key));
        foreach (var o in now.Options)
            if (options.GetValueOrDefault(o.Key, o.Value) is var word && word != o.Choices[o.Normal]) keys["option." + o.Key] = word;
        Write(folder, keys);
    }

    /// <summary>Back to how the mod has them (a removed mod's too).</summary>
    public static void Forget(string folder)
    {
        if (File.Exists(Choices)) Write(folder, []);
    }

    static void Write(string folder, Dictionary<string, string> keys)
    {
        var all = All();
        all.RemoveAll(s => s.Name == Section(folder));
        if (keys.Count > 0) all.Add((Section(folder), keys));
        if (all.Count == 0) { File.Delete(Choices); return; }
        var text = new StringBuilder("# What you chose of your mods' switches and options (the launcher's Mods tab): only what isn't as the mod has it\n");
        foreach (var (name, own) in all.OrderBy(s => s.Name, StringComparer.Ordinal))
        {
            text.Append($"\n[{name}]\n");
            foreach (var (key, value) in own) text.Append($"{key} = {value}\n");
        }
        var made = Choices + ".new";
        File.WriteAllText(made, text.ToString());
        File.Move(made, Choices, true);
    }
}
