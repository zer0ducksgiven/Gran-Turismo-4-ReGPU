// The photos, films and slide show list of a Spec II card, made into ones Z-tune loads. Nothing is written here: the
// caller gets each new file's bytes, to commit with the save. The source is only read.
// A photo or film is a folder "BASCUS-97436" + code with a data file of the same name, a thumbnail, icon.sys and an icon;
// the code is kept. The ciphers are the games' func_001D4D10 / 001D4E60 (the beta's differ only in the second
// generator). Replays, ghosts and replay lists stay: their stream is version 5, GT4's reader takes 4 (func_0044D140).
// A film holds the driver's name: none of its text but car and course labels is ever reported.
using System.Buffers.Binary;
using System.Globalization;
using System.Numerics;
using System.Text;

namespace GT4Launcher;

public static class SpecIIPhotos
{
    /// <summary>A new file: its path in the card ('/' between the folder and the name) and its bytes.</summary>
    public sealed record Entry(string Path, byte[] Bytes);

    /// <summary>Photos and Films are those in Files. Replays, Ghosts, DemoReplays and ReplayLists stay on the Spec II card.</summary>
    public sealed record Result(IReadOnlyList<Entry> Files, IReadOnlyList<SpecIISave.Note> Report,
        int Photos, int Films, int Replays, int Ghosts, int DemoReplays, int ReplayLists);

    const string BetaId = "BASCUS-97436", RetailId = "BASCUS-97328";
    const string MapResource = "specii_save_map.tsv";
    const uint CarTable = 0, CourseTable = 34;

    const int ThumbSize = 0x100, ThumbPlain = 0xF8, ThumbUsed = 0xE8;  // the beta uses 0xF0: its "web replay" flag goes
    const int IconSysSize = 964, MostData = 4 << 20, MostFilmPlain = 0x14040, MostOther = 1 << 20;
    const int ListSize = 0xCC0, ListCount = 0xC80, ListMost = 400;     // LSTSLIDE (func_001D1038)

    // wheel models only Spec II's disc has (wheel/lod and wheel/menu of the two volumes); a film names its wheels
    static readonly HashSet<string> SpecIIWheelModels = new(
        new[] { "audi0018", "mazd0093", "mits0072", "pscl0004", "ttho0036" }
            .Concat(Numbered("pdit", 22)).Concat(Numbered("ttho", 3)).Concat(Numbered("ttka", 2))
            .Concat(Numbered("ttsu", 8)).Concat(Numbered("ttya", 3)), StringComparer.Ordinal);

    static IEnumerable<string> Numbered(string maker, int count) => Enumerable.Range(1, count).Select(i => $"{maker}{i:0000}");

    /// <param name="sourceCardDir">The folder that holds the Spec II save folders.</param>
    /// <param name="targetCardDir">The GT4 card: folders it already has are not made again. May be null or not there.</param>
    public static Result Convert(string sourceCardDir, string? targetCardDir = null)
    {
        var job = new Job(Map.Load(), targetCardDir);
        if (Directory.Exists(sourceCardDir))
            foreach (var dir in Directory.GetDirectories(sourceCardDir).OrderBy(d => System.IO.Path.GetFileName(d), StringComparer.Ordinal))
                job.Folder(dir);
        return job.Done();
    }

    // ---------------------------------------------------------------- the id map's rows that photos and films need

    sealed class Map
    {
        public readonly Dictionary<uint, uint> Car = [], Course = [];
        public readonly HashSet<string> NoCourse = new(StringComparer.Ordinal);                  // labels Z-tune hasn't
        public readonly Dictionary<string, string> DiscCar = new(StringComparer.Ordinal);        // label -> name
        public readonly Dictionary<(string Car, int Paint), int> Colour = [];
        public readonly Dictionary<string, int> PaintCount = new(StringComparer.Ordinal);        // without the disc

        public static Map Load()
        {
            using var stream = typeof(SpecIIPhotos).Assembly.GetManifestResourceStream(MapResource)
                ?? throw new SpecIISave.SaveException("The launcher's Spec II id map is missing.");
            using var reader = new StreamReader(stream, Encoding.UTF8);
            var m = new Map();
            while (reader.ReadLine() is { } line)
            {
                var f = line.Split('\t');
                if (f.Length < 4 || line[0] == '#') continue;
                var space = f[3].IndexOf(' ');
                var label = space < 0 ? f[3] : f[3][..space];
                switch (f[0])
                {
                    case "car": m.Car[Number(f[1])] = Number(f[2]); break;
                    case "carneed": m.DiscCar[label] = f[3][(space + 1)..]; break;
                    case "course": m.Course[Number(f[1])] = Number(f[2]); m.NoCourse.Add(label); break;
                    case "colour": m.Colour[(label, (int)(Number(f[1]) & 0xFF))] = (int)Number(f[2]); break;
                    case "paint": m.PaintCount[label] = (int)Number(f[2]); break;
                }
            }
            return m;
        }

        static uint Number(string s) => s.StartsWith("0x", StringComparison.Ordinal)
            ? uint.Parse(s.AsSpan(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture) : uint.Parse(s, CultureInfo.InvariantCulture);
    }

    // ---------------------------------------------------------------- the card's folders

    sealed class Damaged : Exception;

    sealed class Job(Map map, string? target)
    {
        readonly List<Entry> _files = [];
        readonly List<string> _codes = [];
        readonly Dictionary<string, (string Text, int Count, SortedSet<string> Details)> _notes = [];
        int _photos, _films, _replays, _ghosts, _demos, _lists;

        void Note(string code, string text, IEnumerable<string>? details = null)
        {
            if (!_notes.TryGetValue(code, out var n))
            {
                _codes.Add(code);
                n = (text, 0, new SortedSet<string>(StringComparer.Ordinal));
            }
            foreach (var d in details ?? []) n.Details.Add(d);
            _notes[code] = (n.Text, n.Count + 1, n.Details);
        }

        public Result Done() => new(_files, _codes.Select(code =>
        {
            var (text, count, details) = _notes[code];
            if (details.Count > 0) text += ": " + string.Join(", ", details.Take(8)) + (details.Count > 8 ? ", ..." : "");
            return new SpecIISave.Note(code, text, count);
        }).ToList(), _photos, _films, _replays, _ghosts, _demos, _lists);

        public void Folder(string dir)
        {
            var name = System.IO.Path.GetFileName(dir);
            if (!name.StartsWith(BetaId, StringComparison.OrdinalIgnoreCase)) return;
            var rest = name[BetaId.Length..];
            if (rest.Equals("GAMEDATA", StringComparison.OrdinalIgnoreCase)) return;
            if (rest.Equals("LSTSLIDE", StringComparison.OrdinalIgnoreCase)) Guarded(() => SlideShow(dir, name, RetailId + rest));
            else if (rest.Equals("LSTRPLAY", StringComparison.OrdinalIgnoreCase)) _lists++;
            else if (rest.Length == 8 && rest[0] is 'P' or 'F') Guarded(() => Picture(dir, name, RetailId + rest, rest[0]));
            else if (rest.Length == 8 && rest[0] == 'R') _replays++;
            else if (rest.Length == 8 && rest[0] == 'B') _ghosts++;
            else if (rest.Length == 8 && rest[0] == 'D') _demos++;
            else Note("other-saves", "Other Spec II saves on the card stay there");
        }

        void Guarded(Action work)
        {
            try { work(); }
            catch (Exception e) when (e is Damaged or IOException or UnauthorizedAccessException)
            {
                Note("photo-damaged", "Photos, films or a slide show list on the Spec II card are damaged and were left there");
            }
        }

        bool Taken(string folder) => target != null && Directory.Exists(target) &&
            Directory.EnumerateFileSystemEntries(target).Any(p => string.Equals(System.IO.Path.GetFileName(p), folder, StringComparison.OrdinalIgnoreCase));

        // a photo (kind P) or a film (kind F): all of the folder, or none of it
        void Picture(string dir, string name, string to, char kind)
        {
            if (Taken(to))
            {
                Note("photo-exists", "Photos or films that the GT4 card already has were left as they are");
                return;
            }
            var cipher = kind == 'P' ? Cipher.Photo : Cipher.Film;
            var (body, nonce) = Decrypt(Read(dir, name, MostData), cipher, beta: true) ?? throw new Damaged();
            var film = default(Scene);
            if (kind == 'P')
            {
                if (body[0] != 0xFF || body[1] != 0xD8) throw new Damaged();  // a JPEG
            }
            else
            {
                if (body.Length > MostFilmPlain || !body.AsSpan().StartsWith("PMDI"u8)) throw new Damaged();
                film = ReadScene(body);
                var missing = film.Courses.Where(map.NoCourse.Contains).ToList();
                if (missing.Count > 0)
                {
                    Note("film-course", "Films taken on Spec II's time trial courses stay on the Spec II card, as Z-tune doesn't have those courses", missing);
                    return;
                }
            }

            var thumb = Thumbnail(Read(dir, "thumbnail", ThumbSize));
            var rest = new List<Entry>();
            foreach (var path in Directory.GetFiles(dir).OrderBy(p => System.IO.Path.GetFileName(p), StringComparer.Ordinal))
            {
                var file = System.IO.Path.GetFileName(path);
                if (file.Equals("icon.sys", StringComparison.OrdinalIgnoreCase))
                    rest.Add(new Entry($"{to}/{file}", IconSys(Read(dir, file, IconSysSize))));
                else if (file.EndsWith(".ico", StringComparison.OrdinalIgnoreCase))
                    rest.Add(new Entry($"{to}/{file}", Read(dir, file, MostOther)));
            }

            if (kind == 'F') FilmNotes(body, film!);
            _files.Add(new Entry($"{to}/{to}", Encrypt(body, nonce, cipher, beta: false)));
            _files.Add(new Entry($"{to}/thumbnail", thumb));
            _files.AddRange(rest);
            if (kind == 'P') _photos++;
            else _films++;
        }

        // What a film asks of Z-tune by label. The paint is a number (func_003D63A8 gives it to func_00445880), so the
        // Altezzas' change in the film's body; the colour's label beside it is not read.
        void FilmNotes(byte[] body, Scene film)
        {
            var needs = new List<string>();
            bool painted = false, extra = false;
            foreach (var (car, at) in film.Cars)
            {
                if (map.DiscCar.TryGetValue(car, out var title)) needs.Add(title);
                if (map.Colour.TryGetValue((car, body[at]), out var mine) && mine != body[at])
                {
                    body[at] = (byte)mine;
                    painted = true;
                }
                if (map.PaintCount.TryGetValue(car, out var count) && body[at] >= count) extra = true;
            }
            // (tt_valencia is Z-tune's only with the disc)
            needs.AddRange(film.Courses.Where(c => c == "tt_valencia"));
            needs.AddRange(film.Wheels.Where(SpecIIWheelModels.Contains).Select(w => "wheels " + w));
            if (needs.Count > 0)
                Note("film-needs-disc", "Films that need your Spec II disc (or specii_cars.bin beside gt4pc.exe) in Z-tune: don't develop them without it", needs);
            if (painted) Note("film-colour", "Paint numbers in films were changed so that cars keep their colour (Altezza)");
            if (extra) Note("film-paint", "Films of cars in a paint Spec II added show it only with your Spec II disc set up in Z-tune");
        }

        // The thumbnail's plain: the car's id, the course's, then names (func_001CF1E8 rewrites the car's from its id).
        byte[] Thumbnail(byte[] file)
        {
            if (file.Length != ThumbSize) throw new Damaged();
            var (plain, nonce) = Decrypt(file, Cipher.Thumbnail, beta: true) ?? throw new Damaged();
            var t = new byte[ThumbPlain];
            plain.AsSpan(0, ThumbUsed).CopyTo(t);
            if (U32(t, 4) == CarTable && map.Car.TryGetValue(U32(t, 0), out var car)) Put32(t, 0, car);
            if (U32(t, 12) == CourseTable && map.Course.TryGetValue(U32(t, 8), out var course)) Put32(t, 8, course);
            return Encrypt(t, nonce, Cipher.Thumbnail, beta: false);
        }

        // LSTSLIDE is not encrypted and names the photos by their 7-character codes, which are kept
        void SlideShow(string dir, string name, string to)
        {
            if (Taken(to))
            {
                Note("slide-exists", "The GT4 card has its own slide show list, so Spec II's wasn't copied");
                return;
            }
            var list = Read(dir, name, ListSize);
            if (list.Length != ListSize || U32(list, ListCount) > ListMost) throw new Damaged();
            var files = new List<Entry>();
            foreach (var path in Directory.GetFiles(dir).OrderBy(p => System.IO.Path.GetFileName(p), StringComparer.Ordinal))
            {
                var file = System.IO.Path.GetFileName(path);
                if (file.Equals(name, StringComparison.OrdinalIgnoreCase)) files.Add(new Entry($"{to}/{to}", list));
                else if (file.Equals("icon.sys", StringComparison.OrdinalIgnoreCase))
                    files.Add(new Entry($"{to}/{file}", IconSys(Read(dir, file, IconSysSize))));
                else files.Add(new Entry($"{to}/{file}", Read(dir, file, MostOther)));
            }
            _files.AddRange(files);
        }
    }

    // a file of a save folder, whatever the case of its name; absent or larger than it can be is damage
    static byte[] Read(string dir, string name, int most)
    {
        var path = Directory.EnumerateFiles(dir)
            .FirstOrDefault(p => string.Equals(System.IO.Path.GetFileName(p), name, StringComparison.OrdinalIgnoreCase));
        if (path == null || new FileInfo(path).Length > most) throw new Damaged();
        return File.ReadAllBytes(path);
    }

    // The retail writer's look (func_001CD088): "GRAN TURISMO 4" in full width, the line break after it, then the source's
    // own second line ("Photo data[n]"), and retail's background colour.
    static readonly byte[] Title = System.Convert.FromHexString("826682718260826D814082738274827182688272826C826E81408253");

    static byte[] IconSys(byte[] source)
    {
        if (source.Length != IconSysSize) throw new Damaged();
        var d = (byte[])source.Clone();
        int from = Math.Min(0xC0 + BinaryPrimitives.ReadUInt16LittleEndian(d.AsSpan(6)), 0x104), end = 0x104;
        while (end > from && d[end - 1] == 0) end--;
        var second = d[from..end];
        var title = new byte[0x44];
        Title.CopyTo(title, 0);
        // (an odd last byte gets its 0 back, which the field already has)
        second.AsSpan(0, Math.Min(second.Length, 66 - Title.Length)).CopyTo(title.AsSpan(Title.Length));
        BinaryPrimitives.WriteUInt16LittleEndian(d.AsSpan(6), (ushort)Title.Length);
        for (var i = 0; i < 16; i++) Put32(d, 0x10 + 4 * i, i % 4 == 3 ? 255u : 76u);
        title.CopyTo(d, 0xC0);
        return d;
    }

    // ---------------------------------------------------------------- a film's scene

    /// <summary>The course and name of the scene, each car's label with where its paint number is, and the wheels.</summary>
    sealed record Scene(string[] Courses, List<(string Car, int Paint)> Cars, List<string> Wheels);

    // Chunks are {tag, u32 size with the header, data} (func_0045B7B0). "RHDR" (writer func_0033A2A0, reader
    // func_0033AA58): u8 2, course, race, u8 cars, {car, colour, u8 paint}, a word, then a "CDTL" each (func_0033A1B0):
    // u8 version, front tyre, rear tyre, wheels, wing.
    static Scene ReadScene(byte[] p)
    {
        var at = 0;
        while (true)
        {
            var (tag, size) = Chunk(p, at, p.Length);
            if (tag == "RHDR") break;
            at += size;
        }
        var end = at + Chunk(p, at, p.Length).Size;
        at += 9;  // tag, size, version
        var course = Word(p, ref at, end);
        Word(p, ref at, end);
        if (at >= end) throw new Damaged();
        var cars = new List<(string, int)>();
        for (int n = p[at++], i = 0; i < n; i++)
        {
            var car = Word(p, ref at, end);
            Word(p, ref at, end);
            if (at >= end) throw new Damaged();
            cars.Add((car, at++));
        }
        var wheels = new List<string>();
        if (end - at < 4) throw new Damaged();
        at += 4;  // a word (func_0045B1B8), before the chunks
        while (end - at >= 8)
        {
            var (tag, size) = Chunk(p, at, end);
            if (tag == "CDTL")
            {
                var word = at + 9;
                Word(p, ref word, at + size);
                Word(p, ref word, at + size);
                wheels.Add(Word(p, ref word, at + size));
            }
            at += size;
        }
        return new Scene([course], cars, wheels);
    }

    static (string Tag, int Size) Chunk(byte[] p, int at, int end)
    {
        if (end - at < 8) throw new Damaged();
        var size = U32(p, at + 4);
        if (size < 8 || size > (uint)(end - at)) throw new Damaged();
        return (Encoding.Latin1.GetString(p, at, 4), (int)size);
    }

    static string Word(byte[] p, ref int at, int end)
    {
        var length = at >= 0 && at < end ? p.AsSpan(at, end - at).IndexOf((byte)0) : -1;
        if (length < 0) throw new Damaged();
        var word = Encoding.Latin1.GetString(p, at, length);
        at += length + 1;
        return word;
    }

    // ---------------------------------------------------------------- the ciphers

    /// <summary>Two words of the file change places a fraction of the way into it, twice; thumbnails and films also have
    /// their bytes shuffled. The fractions are the writers': 001CF400, 001D0B28, 001D0698 (beta 001AC970, 001AF5B0, 001AF120).</summary>
    internal sealed record Cipher(float A, float B, bool Shuffled)
    {
        public static readonly Cipher Thumbnail = new(F(0x3EA0D979), F(0x3EEFF200), true);
        public static readonly Cipher Photo = new(F(0x3F2E4F76), F(0x3ECED916), false);
        public static readonly Cipher Film = new(F(0x3F278194), F(0x3EB0FCB4), true);

        static float F(int bits) => BitConverter.Int32BitsToSingle(bits);
    }

    /// <summary>How the fraction's product is rounded: GT4's PC build (to nearest), the PS2's FPU (towards zero), or not at all.</summary>
    internal enum Rounding { Nearest, TowardsZero, Exact }

    static void Swap(byte[] d, int at, int span, float f, Rounding rounding)
    {
        var exact = (double)f * (span - 4);
        var v = (float)exact;
        if (rounding == Rounding.TowardsZero && v > exact) v = MathF.BitDecrement(v);
        var other = at + (int)(rounding == Rounding.Exact ? exact : v);
        for (var i = 0; i < 4; i++) (d[at + i], d[other + i]) = (d[other + i], d[at + i]);
    }

    // swaps (k, j) of the bytes after the first word, k from the last down (the draws: SpecIISave.Target)
    static void Shuffle(byte[] d, uint seed, bool undo, SpecIISave.Draw rule)
    {
        var n = d.Length - 4;
        var other = SpecIISave.Targets(seed, n, rule);
        for (var step = 1; step < n; step++)
        {
            var k = undo ? step : n - step;
            (d[4 + k], d[4 + other[k]]) = (d[4 + other[k]], d[4 + k]);
        }
    }

    // whether every draw rule's shuffle gives the same block
    static bool SameForAll(byte[] d, uint seed) =>
        SpecIISave.MustAgree(seed, d.Length - 4).TrueForAll(p => d[4 + p.A] == d[4 + p.B]);

    /// <summary>File bytes to the plain (all of it, filler too: the checksum covers it) and its first cipher word. Null if
    /// the size or the checksum is wrong. A file of the beta's is tried as the PS2 wrote it first.</summary>
    internal static (byte[] Plain, uint Nonce)? Decrypt(byte[] file, Cipher cipher, bool beta)
    {
        var n = file.Length;
        if (n < 0x40 || n % 0x40 != 0) return null;
        Rounding[] order = beta
            ? [Rounding.TowardsZero, Rounding.Nearest, Rounding.Exact]
            : [Rounding.Nearest, Rounding.TowardsZero, Rounding.Exact];
        foreach (var rounding in order)
        {
            var d = (byte[])file.Clone();
            Swap(d, 0, n, cipher.B, rounding);
            if (cipher.Shuffled) Shuffle(d, U32(d, 0), undo: true, DrawOf(rounding));
            Swap(d, 4, n - 4, cipher.A, rounding);
            uint k0 = U32(d, 0), k4 = U32(d, 4);
            var mt = new Mt(k4 + k0);
            var second = new Generator(k4 ^ k0, beta);
            var p = new byte[n - 8];
            for (var i = 0; i < p.Length; i += 4) Put32(p, i, (U32(d, 8 + i) + second.Next()) ^ mt.Next());
            if (SpecIISave.Crc32(p) == k4) return (p, k0);
        }
        return null;
    }

    static SpecIISave.Draw DrawOf(Rounding rounding) => rounding switch
    {
        Rounding.Nearest => SpecIISave.Draw.Ztune,
        Rounding.TowardsZero => SpecIISave.Draw.Ps2,
        _ => SpecIISave.Draw.Pcsx2,
    };

    /// <summary>The plain's length is 8 short of a multiple of 0x40. GT4's PC build reads the nearest rounding only, so a
    /// file for it is given a first word (from the nonce up) under which every draw rule shuffles it the same.</summary>
    internal static byte[] Encrypt(byte[] plain, uint nonce, Cipher cipher, bool beta, Rounding rounding = Rounding.Nearest)
    {
        var n = plain.Length + 8;
        var k4 = SpecIISave.Crc32(plain);
        for (var attempt = 0; ; attempt++, nonce++)
        {
            var mt = new Mt(k4 + nonce);
            var second = new Generator(k4 ^ nonce, beta);
            var d = new byte[n];
            Put32(d, 0, nonce);
            Put32(d, 4, k4);
            for (var i = 0; i < plain.Length; i += 4) Put32(d, 8 + i, (U32(plain, i) ^ mt.Next()) - second.Next());
            Swap(d, 4, n - 4, cipher.A, rounding);
            if (cipher.Shuffled)
            {
                // (a film too big to find one for keeps its nonce's rule, the reader's)
                if (!beta && attempt < 32 && !SameForAll(d, nonce)) continue;
                Shuffle(d, nonce, undo: false, DrawOf(rounding));
            }
            Swap(d, 0, n, cipher.B, rounding);
            return d;
        }
    }

    static uint U32(byte[] b, int at) => BinaryPrimitives.ReadUInt32LittleEndian(b.AsSpan(at));
    static void Put32(byte[] b, int at, uint v) => BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(at), v);

    // MT19937
    struct Mt
    {
        readonly uint[] _s;
        int _i;

        public Mt(uint seed)
        {
            _s = new uint[624];
            _s[0] = seed;
            for (var i = 1; i < 624; i++) _s[i] = 1812433253u * (_s[i - 1] ^ _s[i - 1] >> 30) + (uint)i;
            _i = 624;
        }

        public uint Next()
        {
            if (_i >= 624)
            {
                for (var k = 0; k < 624; k++)
                {
                    var y = _s[k] & 0x80000000 | _s[(k + 1) % 624] & 0x7FFFFFFF;
                    _s[k] = _s[(k + 397) % 624] ^ y >> 1 ^ ((y & 1) != 0 ? 0x9908B0DF : 0);
                }
                _i = 0;
            }
            var v = _s[_i++];
            v ^= v >> 11;
            v ^= v << 7 & 0x9D2C5680;
            v ^= v << 15 & 0xEFC60000;
            return v ^ v >> 18;
        }
    }

    // the games' second generator (func_00579330). The beta turns each byte's bits around first (its table at 0x731C98)
    struct Generator(uint seed, bool beta)
    {
        uint _v = seed;

        public uint Next()
        {
            _v = _v * 17 + 17;
            if (!beta) return _v ^ BitOperations.RotateLeft(_v, 16);
            uint y = 0;
            for (var bit = 0; bit < 32; bit++) y |= (_v >> bit & 1) << (bit & ~7 | 7 - (bit & 7));
            return y ^ BitOperations.RotateLeft(y * 257 + 257, 16);
        }
    }
}
