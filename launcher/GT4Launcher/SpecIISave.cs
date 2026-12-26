// A Spec II save (the GT4 Online beta's format, SCUS-97436) made into a Z-tune save (retail GT4's, SCUS-97328).
// The layouts are the two games' own pack functions (retail func_0043AAF0 and func_0043B168; the beta's 0x316B78 and
// 0x3173C8). The ids that differ between the two discs are in Data/specii_save_map.tsv (tools/specii_save_map.py).
// The source is only read. Online account fields are never looked at. The card's photos, films and slide show list are
// SpecIIPhotos.cs's.
using System.Buffers.Binary;
using System.Globalization;
using System.Numerics;
using System.Text;
using System.Text.RegularExpressions;

namespace GT4Launcher;

public static class SpecIISave
{
    public sealed class Options
    {
        /// <summary>Keep the paints Spec II adds to the disc's cars: Z-tune shows them with the Spec II disc set up.</summary>
        public bool KeepSpecIIPaints { get; init; } = true;
        /// <summary>Write over a GT4 save (and modevents.ini) already in the output card.</summary>
        public bool Overwrite { get; init; }
    }

    public sealed record Note(string Code, string Text, int Count);

    /// <summary>What a save holds. CarKey is the car driven (its key on the Spec II disc), Car its name where the map has
    /// one. The A-spec points are as Spec II totals them, and as GT Mode in Z-tune will.</summary>
    public sealed record Summary(uint? CarKey, string? Car, long Credits, int Cars, int Days, int LicencesPassed, int RacesWon,
        int LapRecords, int ASpecPoints, int ASpecPointsZTune);

    public sealed record Result(string SaveDir, string ModEvents, Summary Summary, IReadOnlyList<Note> Report);

    /// <summary>The message is for the player.</summary>
    public sealed class SaveException(string message, Exception? inner = null) : Exception(message, inner);

    const string MapResource = "specii_save_map.tsv";
    const string ModEventsName = "modevents.ini";
    const ulong None = ulong.MaxValue;
    const uint Magic = 0xFF60BAD3, NoTime = 0x157529FF, NoResult = 0x0000FFF0;
    const uint NoRace = 0xFFFFFFF0; // a RACE key neither disc has (the map's racekey rows)
    const int DayZero = 2453462; // the diary's first day, 2005-04-02 (func_0042F4F0)

    // table numbers of the 64-bit ids, table << 32 | row key (retail D_006234B0, the same list in the beta)
    const uint CarTable = 0, WheelTable = 29, CourseTable = 34, RaceTable = 35, EnemyTable = 38, VariationTable = 42, TableCount = 43;

    // file and payload sizes; "game" is what the payload's header covers (func_0043AA00, beta 0x316A68)
    internal const int BetaFile = 237952, BetaPayload = 0x3A178, BetaGame = 0x3A170, BetaSlot = 0x540, BetaCar = 0x500;
    internal const int RetailFile = 237760, RetailPayload = 0x3A0B8, RetailGame = 0x3A080, RetailSlot = 0x500, RetailCar = 0x4C0;
    internal const int BetaGarage = 0x40 + 1000 * BetaSlot, RetailGarage = 0x40 + 1000 * RetailSlot;
    const int CarData = 0x4B8; // retail's packed car (func_0043E098); the rest of RetailCar is zero

    // ---------------------------------------------------------------- the entry points

    public static Summary Read(string saveDir) => Guard(() =>
    {
        var map = IdMap.Load();
        return Summarize(Source.Load(saveDir), map);
    });

    public static Result Convert(string specIISaveDir, string outCardDir, Options? options = null) => Guard(() =>
    {
        options ??= new Options();
        var card = OutputCard(outCardDir);
        var map = IdMap.Load();
        var src = Source.Load(specIISaveDir);
        NotTheSource(card, specIISaveDir, src.Dir);
        var job = new Job(src, map, options);
        job.Run();
        var files = SaveFiles(src, job);
        // the card's photos, films and slide show list go into the same write
        var photos = src.Card == null ? null : SpecIIPhotos.Convert(src.Card, card);
        foreach (var n in photos?.Report ?? []) job.Report.Add(n.Code, n.Text, count: n.Count);
        job.Report.Add("arcade-open", "Spec II has every Arcade car and track open; Z-tune opens what the save has earned (the launcher's \"All of Arcade\" cheat opens the rest)");
        StaysBehind(photos, job.Resume, job.Report);
        var more = (photos?.Files ?? []).Select(f => (f.Path, f.Bytes)).ToList();
        var (saveDir, modEvents) = Commit(card, files, more, options.Overwrite, job.Report);
        return new Result(saveDir, modEvents, Summarize(src, map), job.Report.Notes());
    });

    // replays and ghosts are another stream version in GT4 (func_0044D140), so they and their play list stay
    static void StaysBehind(SpecIIPhotos.Result? card, bool resume, ReportList report)
    {
        const string text = "The online account and online settings stay on the Spec II card";
        var end = resume ? "" : "; the menus start at their top";
        if (card == null)
        {
            report.Add("stays-behind", text + end + ". Only the save's own folder was read: photos and films come along when the memory "
                + "card's folder is chosen, and any replays and ghosts stay");
            return;
        }
        static string Count(int n, string what) => n == 1 ? "1 " + what : $"{n} {what}s";
        var more = new List<string>();
        var replays = card.Replays + card.DemoReplays;
        if (replays > 0) more.Add(Count(replays, "replay"));
        if (card.Ghosts > 0) more.Add(Count(card.Ghosts, "ghost"));
        if (card.ReplayLists > 0) more.Add("the replay play list");
        var list = more.Count < 2 ? string.Concat(more) : string.Join(", ", more.Take(more.Count - 1)) + " and " + more[^1];
        report.Add("stays-behind", text + end + (more.Count == 0 ? "" : ". Z-tune can't load Spec II's replays or ghosts, so these stay there too: " + list));
    }

    static T Guard<T>(Func<T> work)
    {
        try { return work(); }
        catch (SaveException) { throw; }
        catch (IOException e) { throw new SaveException("A file couldn't be read or written: " + e.Message, e); }
        catch (UnauthorizedAccessException e) { throw new SaveException("A file couldn't be read or written: " + e.Message, e); }
        catch (Exception e) { throw new SaveException("This save couldn't be converted: its data isn't what a Spec II save holds.", e); }
    }

    // ---------------------------------------------------------------- the source

    internal sealed class Source
    {
        public required byte[] Payload;   // GAMEDATA, decrypted (BetaPayload bytes)
        public required uint Nonce;       // its first cipher word, kept
        public required byte[] Garage;    // the garage file as it is
        public required byte[] Index;     // its index block, decrypted
        public required uint Key;         // the garage file's key (GAMEDATA's garage tail)
        public byte[]? IconSys, Icon;
        public required string Dir;       // the save's folder
        public string? Card;              // the card folder it was found in, when that was given

        public static Source Load(string given)
        {
            var dir = FindSaveDir(given);
            var data = ReadExact(Child(dir, Saves.SpecIISave, file: true)!, BetaFile, "game data file");
            var garagePath = Child(dir, "garage", file: true) ?? throw new SaveException("This Spec II save has no garage file.");
            var garage = ReadExact(garagePath, BetaGarage, "garage file");
            var (payload, nonce) = DecryptData(data) ?? throw new SaveException("The Spec II game data file is damaged (its checksum is wrong).");
            if (U32(payload, 0) != Magic || U32(payload, 4) != unchecked((uint)-(BetaGame - 0x10)) || U32(payload, 8) != Crc32(payload.AsSpan(0x10, BetaGame - 0x10)))
                throw new SaveException("The Spec II game data file is damaged (its header is wrong).");
            var key = U32(payload, 0x13624);
            var index = DecryptIndex(garage.AsSpan(0, 0x40).ToArray(), key, beta: true);
            // another key's block decrypts to noise; 0x08..0x2B are never written (func_001CE630)
            if (U32(index, 0x38) != key && index.AsSpan(0x08, 0x24).ContainsAnyExcept((byte)0))
                throw new SaveException("The garage file doesn't belong to this save (its key is another).");
            return new Source
            {
                Payload = payload, Nonce = nonce, Garage = garage, Index = index, Key = key,
                Dir = dir, Card = dir == given ? null : given,
                IconSys = Optional(dir, "icon.sys", 964), Icon = Optional(dir, "icon0.ico", 1 << 20),
            };
        }

        static string FindSaveDir(string dir)
        {
            if (!Directory.Exists(dir)) throw new SaveException("The Spec II save's folder isn't there.");
            if (Child(dir, Saves.SpecIISave, file: true) != null) return dir;
            if (Child(dir, Saves.SpecIISave, file: false) is { } sub && Child(sub, Saves.SpecIISave, file: true) != null) return sub;
            if (Child(dir, Saves.Gt4Save, file: true) != null || Child(dir, Saves.Gt4Save, file: false) != null)
                throw new SaveException("This is a GT4 save, not a Spec II one.");
            throw new SaveException("There's no Spec II save in this folder.");
        }

        static byte[] ReadExact(string path, int size, string what)
        {
            var length = new FileInfo(path).Length;
            if (length != size) throw new SaveException($"The Spec II {what} has the wrong size ({length} bytes instead of {size}).");
            return File.ReadAllBytes(path);
        }

        static byte[]? Optional(string dir, string name, int most) =>
            Child(dir, name, file: true) is { } p && new FileInfo(p).Length <= most ? File.ReadAllBytes(p) : null;
    }

    // names as the card has them, whatever their case (Linux, macOS)
    static string? Child(string dir, string name, bool file) =>
        (file ? Directory.EnumerateFiles(dir) : Directory.EnumerateDirectories(dir))
            .FirstOrDefault(p => string.Equals(Path.GetFileName(p), name, StringComparison.OrdinalIgnoreCase));

    // ---------------------------------------------------------------- the id map

    internal sealed class IdMap
    {
        public readonly Dictionary<uint, uint> Car = [], Enemy = [], Course = [], RaceKey = [], SpecCar = [];
        public readonly Dictionary<uint, string> CarName = [], NeedsDisc = [];
        public readonly Dictionary<uint, int> Colour = [], PaintCount = [];
        public readonly Dictionary<ulong, ulong> Part = [];
        public readonly Dictionary<ulong, string> PartDrop = [];
        public readonly Dictionary<ulong, (ulong To, string Name)> PartNeed = []; // Z-tune's ids that need the disc
        public readonly Dictionary<uint, string> WheelNone = [];
        public readonly HashSet<uint> Rival = [];
        public readonly Dictionary<uint, List<ulong>> Stock = [];
        public readonly HashSet<uint> WheelOnly = [], CarList = [];
        public readonly HashSet<uint> ArcCourse = [], SpecCars = []; // the Arcade's courses; Spec II 1.10's cars
        public readonly List<int> Count2 = [], CountZ = [];          // the result words each game's GT Mode totals
        public readonly Dictionary<int, int> Race = [], Present = [];
        public readonly Dictionary<int, string> ModRace = [];
        public readonly Dictionary<int, string> RaceLost = [];
        public readonly Dictionary<string, string> RaceName = new(StringComparer.Ordinal);
        public readonly HashSet<string> SeriesLen = new(StringComparer.Ordinal);
        public int Family = -1; // the Family Cup's result word: GT4 counts its points, Spec II doesn't

        public static IdMap Load()
        {
            using var stream = typeof(SpecIISave).Assembly.GetManifestResourceStream(MapResource)
                ?? throw new SaveException("The launcher's Spec II id map is missing.");
            using var reader = new StreamReader(stream, Encoding.UTF8);
            var m = new IdMap();
            while (reader.ReadLine() is { } line)
            {
                if (line.Length == 0 || line[0] == '#') continue;
                var f = line.Split('\t');
                string from = f[1], to = f[2], name = f.Length > 3 ? f[3] : "-";
                switch (f[0])
                {
                    case "car": m.Car[N(from)] = N(to); m.SpecCar[N(to)] = N(from); m.CarName[N(from)] = name; break;
                    case "carneed": m.NeedsDisc[N(from)] = name; m.CarName[N(from)] = name[(name.IndexOf(' ') + 1)..]; break;
                    case "enemy": m.Enemy[N(from)] = N(to); break;
                    case "part": m.Part[L(from)] = L(to); break;
                    case "partdrop": m.PartDrop[L(from)] = name; break;
                    case "stock":
                        if (!m.Stock.TryGetValue(N(from), out var parts)) m.Stock[N(from)] = parts = [];
                        parts.Add(L(to));
                        break;
                    case "partneed": m.PartNeed[L(from)] = (L(to), name); break;
                    case "wheelonly": m.WheelOnly.Add(N(from)); break;
                    case "wheelnone": m.WheelNone[N(from)] = name; break;
                    case "rival": m.Rival.Add(N(from)); break;
                    case "race": m.Race[(int)N(from)] = (int)N(to); if (name == "family") m.Family = (int)N(from); break;
                    case "racekey": m.RaceKey[N(from)] = N(to); break;
                    case "racename": m.RaceName[from] = to; break;
                    case "serieslen": m.SeriesLen.Add(from); break;
                    case "modrace": m.ModRace[(int)N(from)] = name; break;
                    case "racelost": m.RaceLost[(int)N(from)] = name; break;
                    case "course": m.Course[N(from)] = N(to); break;
                    case "colour": m.Colour[N(from)] = (int)N(to); break;
                    case "paint": m.PaintCount[N(from)] = (int)N(to); break;
                    case "present": m.Present[(int)N(from)] = (int)N(to); break;
                    case "carlist": m.CarList.Add(N(from)); break;
                    case "count2": m.Count2.Add((int)N(from)); break;
                    case "countz": m.CountZ.Add((int)N(from)); break;
                    case "arcourse": m.ArcCourse.Add(N(from)); break;
                    case "speciicar": m.SpecCars.Add(N(from)); break;
                    default: throw new SaveException("The launcher's Spec II id map has a line it doesn't know.");
                }
            }
            return m;
        }

        static ulong L(string s) => s.StartsWith("0x", StringComparison.Ordinal)
            ? ulong.Parse(s.AsSpan(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture) : ulong.Parse(s, CultureInfo.InvariantCulture);
        static uint N(string s) => (uint)L(s);

        /// <summary>A car id as Z-tune knows it. An opponent's row only Spec II has becomes the car it is.</summary>
        public ulong CarId(ulong id)
        {
            if (id == None) return id;
            uint table = (uint)(id >> 32), key = (uint)id;
            if (table == CarTable && Car.TryGetValue(key, out var mine)) return mine;
            if (table == EnemyTable && Enemy.TryGetValue(key, out var car)) return car;
            return id;
        }

        /// <summary>The Spec II car key a source id stands for, where it can be told.</summary>
        public uint? SpecKey(ulong id)
        {
            if (id == None) return null;
            uint table = (uint)(id >> 32), key = (uint)id;
            if (table == CarTable) return key;
            if (table == EnemyTable && Enemy.TryGetValue(key, out var car)) return SpecCar.GetValueOrDefault(car, car);
            return null;
        }
    }

    // ---------------------------------------------------------------- the report

    internal sealed class ReportList
    {
        readonly List<string> _order = [];
        readonly Dictionary<string, (string Text, int Count, List<string> Details)> _notes = [];

        public void Add(string code, string text, string? detail = null, int count = 1)
        {
            if (!_notes.TryGetValue(code, out var n))
            {
                _order.Add(code);
                n = (text, 0, []);
            }
            if (detail != null && !n.Details.Contains(detail)) n.Details.Add(detail);
            _notes[code] = (n.Text, n.Count + count, n.Details);
        }

        public List<Note> Notes() => _order.Select(code =>
        {
            var (text, count, details) = _notes[code];
            if (details.Count > 0) text += ": " + string.Join(", ", details.Take(8)) + (details.Count > 8 ? ", ..." : "");
            return new Note(code, text, count);
        }).ToList();
    }

    // ---------------------------------------------------------------- the conversion

    sealed class Job(Source src, IdMap map, Options options)
    {
        public readonly byte[] Out = new byte[RetailPayload];
        public readonly byte[] Garage = new byte[RetailGarage];
        public readonly SortedDictionary<string, uint> ModEvents = new(StringComparer.Ordinal);
        public readonly ReportList Report = new();
        readonly byte[] _in = src.Payload;
        public bool Resume;       // a championship to be resumed: the menu position goes with it
        bool _noFavourites;       // every favourite course was one Z-tune hasn't

        public void Run()
        {
            Common();
            Diary();
            GarageSection();
            RaceWords();
            CourseRecords();
            Licences();
            Available();
            Favourites(0x38650, 0x385D0, courses: false);
            Favourites(0x38760, 0x386E0, courses: true);
            Presents();
            Championship();
            UsedCars();
            OptionsSection();
            Put32(Out, 0, Magic);
            Put32(Out, 4, unchecked((uint)-(RetailGame - 0x10)));
            Put32(Out, 8, Crc32(Out.AsSpan(0x10, RetailGame - 0x10)));
        }

        // any 64-bit id copied: the game indexes its tables by the high word without looking (func_00443E90)
        static bool Senseless(ulong id) => id != None && (uint)(id >> 32) >= TableCount;

        ulong Good(ulong id)
        {
            if (!Senseless(id)) return id;
            Report.Add("bad-id", BadIds);
            return None;
        }

        const string BadIds = "Ids that made no sense were cleared";

        // names, records, money won, B-spec experience (func_0043B168 copies the block raw); the beta's has three fields more
        void Common()
        {
            if (U32(_in, 0x90) != 0) Report.Add("gt4-import", "Spec II's note that a GT4 save was imported has no place in GT4");
            _in.AsSpan(0x10, 0x80).CopyTo(Out.AsSpan(0x10));
            Out[0x90] = Math.Min(_in[0x94], (byte)2);             // met_type
            _in.AsSpan(0xE8, 0x180).CopyTo(Out.AsSpan(0xA4));     // B-spec experience
        }

        // the calendar ring: a count, 2922 days of 16 bytes, today's number (func_0042F578)
        void Diary()
        {
            const int from = 0x270, to = 0x230, entries = 2922;
            var count = Math.Clamp((int)U32(_in, from), 0, entries);
            Put32(Out, to, (uint)count);
            _in.AsSpan(from + 4, 16 * count).CopyTo(Out.AsSpan(to + 4));
            Put32(Out, to + 0xB6A4, U32(_in, from + 0xB6A4));
            for (var i = 0; i < count; i++)
            {
                var e = to + 4 + 16 * i;
                var type = Out[e];
                var id = U64(Out, e + 8);
                if (type is < 1 or > 8 || id == None) continue; // (a day with nothing has stack bytes there)
                uint table = (uint)(id >> 32), key = (uint)id;
                if (type is 1 or 2 && map.SpecKey(id) is { } car) Out[e + 1] = (byte)NotePaint(car, Out[e + 1]);
                if (table >= TableCount)
                {
                    id = (ulong)RaceTable << 32 | NoRace; // (func_00443E90 doesn't check the table number)
                    Report.Add("bad-id", BadIds);
                }
                else if (table is CarTable or EnemyTable) id = CarNoted(id);
                else if (table == RaceTable && map.RaceKey.TryGetValue(key, out var race))
                {
                    id = (ulong)RaceTable << 32 | race;
                    if (race == NoRace) Report.Add("diary-unnamed", "Diary days of races Z-tune doesn't have keep the day, without the race's name");
                }
                else if (table == CourseTable && map.Course.TryGetValue(key, out var course))
                {
                    id = (ulong)CourseTable << 32 | course;
                    Report.Add("diary-course", "Diary runs on Spec II's time trial courses are on the course itself");
                }
                else if (table == WheelTable && (map.WheelOnly.Contains(key) || map.WheelNone.ContainsKey(key)))
                    Report.Add("diary-wheel", "Diary days of buying wheels only Spec II has may show no wheel name");
                Put64(Out, e + 8, id);
            }
        }

        // the paint number byte (variation order) of a car, by its Spec II key
        (int Paint, bool Extra) Paint(uint car, int paint)
        {
            if (paint is < 0 or > 0x7F) return (paint, false);
            if (map.Colour.TryGetValue(car << 8 | (uint)paint, out var mine)) paint = mine;
            var extra = map.PaintCount.TryGetValue(car, out var count) && paint >= count;
            return (extra && !options.KeepSpecIIPaints ? 0 : paint, extra);
        }

        // the same, for a paint that is shown (the Altezzas' numbers differ)
        int NotePaint(uint car, int paint)
        {
            if (paint is >= 0 and <= 0x7F && map.Colour.TryGetValue(car << 8 | (uint)paint, out var mine) && mine != paint)
                Report.Add("colour", "Paint numbers were changed so that cars keep their colour (Altezza)");
            return Paint(car, paint).Paint;
        }

        // a car id as Z-tune knows it
        ulong CarNoted(ulong id)
        {
            if (id != None && (uint)(id >> 32) == EnemyTable && map.Enemy.ContainsKey((uint)id))
                Report.Add("enemy-row", "Cars noted as one of Spec II's own prize or opponent rows are noted as the plain car");
            return map.CarId(id);
        }

        void ReportPaint()
        {
            if (options.KeepSpecIIPaints) Report.Add("paint-needs-disc", "Cars in a paint Spec II added: it shows only with your Spec II disc set up in Z-tune");
            else Report.Add("paint-reset", "Cars in a paint Spec II added were given their first paint");
        }

        void ReportImported(uint car)
        {
            if (map.NeedsDisc.ContainsKey(car))
                Report.Add("car-needs-disc", "Cars that need your Spec II disc (or specii_cars.bin beside gt4pc.exe) to show in Z-tune", map.CarName[car]);
        }

        // 1000 records of 32 bytes, the tail, the car being driven (func_00435A90); the other developed cars are in `garage`
        void GarageSection()
        {
            var riding = (int)U32(_in, 0x13620);
            if (riding is < -1 or >= 1000)
            {
                riding = -1;
                Report.Add("bad-id", BadIds);
            }
            _in.AsSpan(0x13620, 0x1C).CopyTo(Out.AsSpan(0x135E0));
            Put32(Out, 0x135E0, (uint)riding);
            var index = Index();

            // the garage file as the game makes a new one: each byte the low byte of MT(key) xor the LCG's (func_001CE630)
            var mt = new Mt(src.Key);
            var lcg = new Lcg(src.Key, beta: false);
            for (var i = 0x40; i < RetailGarage; i++) Garage[i] = (byte)(mt.Next() ^ lcg.Next());
            EncryptIndexForAll(index, src.Key).CopyTo(Garage, 0);

            for (var i = 0; i < 1000; i++) Record(i, riding);
            var (current, _) = Car(_in.AsSpan(0x1363C, BetaCar), count: riding >= 0);
            current.CopyTo(Out, 0x135FC);
        }

        // the garage file's index block: money, two save counters, stamps, key (func_001CE868)
        byte[] Index()
        {
            var index = (byte[])src.Index.Clone();
            uint counter = U32(_in, 0x13638), a = U32(index, 0x2C), b = U32(index, 0x30);
            if (counter != a && counter != b)
            {
                Put32(Out, 0x135F8, a != 0 ? a : b); // what the beta adopts (0x1A8F10); GT4 would refuse the pair
                Report.Add("counter-repaired", "The save and its garage file were a step apart, which Spec II allows: they were matched");
            }
            if (U32(index, 0x38) != src.Key) Report.Add("garage-key", "The garage file's key was put right");
            Put32(index, 0x38, src.Key);
            if (U32(index, 0x3C) == 0) Put32(index, 0x3C, 1);
            return index;
        }

        // one record, and its slot in the garage file when the car has been built by driving it (bit 1)
        void Record(int i, int riding)
        {
            int from = 0xB920 + 0x20 * i, to = 0xB8E0 + 0x20 * i;
            ulong id = Good(U64(_in, from)), flags = U64(_in, from + 8), more = U64(_in, from + 0x18);
            var occupied = (flags & 1) != 0;
            if (map.SpecKey(id) is { } car)
            {
                var (_, extra) = Paint(car, (int)(flags >> 2 & 0x7F));
                var paint = NotePaint(car, (int)(flags >> 2 & 0x7F));
                flags = flags & ~(0x7FUL << 2) | (ulong)paint << 2;
                if (occupied && !map.SpecCars.Contains(car))
                    Report.Add("unknown-car", "Cars that Spec II 1.10 doesn't have were carried as they are: only Spec II 1.10 saves are supported");
                if (occupied && i == riding && map.NeedsDisc.ContainsKey(car))
                    Report.Add("driving-needs-disc", "The car you are driving needs your Spec II disc (or specii_cars.bin beside gt4pc.exe): without it Z-tune closes when you open Home",
                        map.CarName[car]);
                if (occupied) ReportImported(car);
                if (occupied && extra) ReportPaint();
            }
            flags &= (1UL << 45) - 1; // bits 45 up are Z-tune's driving aids mark
            if (occupied && (more >> 10 & 0x7F) != 127) Report.Add("race-numbers", "Cars had a race number, which GT4 doesn't keep");
            more &= 0xFFFFFFFF000003FF; // bits 0..9: how lately driven; 10..16 are the beta's race number
            Put64(Out, to, CarNoted(id));
            Put64(Out, to + 0x10, U64(_in, from + 0x10));

            if ((flags & 2) != 0)
            {
                var (plain, _, check) = DecryptSlot(src.Garage.AsSpan(0x40 + BetaSlot * i, BetaSlot).ToArray(), src.Key, i, beta: true);
                if (Crc32(plain.AsSpan(0, BetaCar)) == check)
                {
                    // (the driven car's slot is old or filler: its car is the one in GAMEDATA)
                    var (converted, oil) = Car(plain.AsSpan(0, BetaCar), count: i != riding);
                    var slot = new byte[RetailSlot - 8];
                    converted.CopyTo(slot, 0);
                    var seed = Crc32(slot.AsSpan(0, RetailCar)) ^ unchecked((uint)i * 0x9E3779B1);
                    EncryptSlotForAll(slot, src.Key, i, seed, RetailCar).CopyTo(Garage, 0x40 + RetailSlot * i);
                    // Z-tune's note of the oil used, in the record (gt4_oil_keep, src/game/runtime/vspec_car.c)
                    if (i != riding && occupied)
                        more = more & 0xFFFFFFFF000003FF | (ulong)(oil << 10 | 0xA6u << 24);
                }
                else if (i != riding)
                {
                    flags &= ~2UL; // the game builds it again from the record
                    if (occupied)
                        Report.Add("car-restocked", "Developed cars couldn't be read from the garage file and come back as they were bought",
                            map.SpecKey(id) is { } k ? map.CarName.GetValueOrDefault(k, $"car {k}") : null);
                    else Report.Add("deleted-car-stock", "Sold or deleted cars had no readable copy of their parts");
                }
            }
            Put64(Out, to + 8, flags);
            Put64(Out, to + 0x18, more);
        }

        // A packed car: three settings sheets (0x190 bytes in the beta, 0x178 in GT4), then wheels, sheet in use, parts owned
        // and wear, the same in both. Returns the car, and how much of its oil is used (0..100).
        (byte[] Car, uint Oil) Car(ReadOnlySpan<byte> from, bool count)
        {
            var car = new byte[CarData];
            var notes = new Dictionary<(string Code, string? Detail), string>();
            void Say(string code, string text, string? detail = null) => notes[(code, detail)] = text;
            ulong Checked(ulong id)
            {
                if (!Senseless(id)) return id;
                Say("bad-id", BadIds);
                return None;
            }
            var first = map.SpecKey(U64(from, 0));
            for (var k = 0; k < 3; k++)
            {
                int b = k * 0x190, a = k * 0x178;
                from.Slice(b, 0x169).CopyTo(car.AsSpan(a));
                if (from.Slice(b + 0x16A, 5).ContainsAnyExcept((byte)0))
                    Say("setting-dropped", "Cars had settings GT4 doesn't have (Spec II's weight roller or extra suspension ones)");
                const string prize = "Cars noted as one of Spec II's own prize or opponent rows are noted as the plain car";
                ulong id = Checked(U64(car, a)), made = Checked(U64(car, a + 8)), variation = Checked(U64(car, a + 0x10));
                var key = map.SpecKey(id);
                if (id != None && (uint)(id >> 32) == EnemyTable && map.Enemy.ContainsKey((uint)id)) Say("enemy-row", prize);
                // +8: the opponent row a prize car was made from (func_00444690), none for a plain car (func_00444480)
                if (made != None && (uint)(made >> 32) == EnemyTable && map.Enemy.ContainsKey((uint)made))
                {
                    Say("enemy-row", prize);
                    made = None;
                }
                Put64(car, a, map.CarId(id));
                Put64(car, a + 8, map.CarId(made));
                Put64(car, a + 0x10, variation);
                if (key is { } spec)
                {
                    // the variation (the car's paint set) of a car Z-tune keeps under a new key is that key
                    if (map.Car.TryGetValue(spec, out var mine) && variation != None)
                        Put64(car, a + 0x10, (ulong)VariationTable << 32 | mine);
                    car[a + 0x18] = (byte)Paint(spec, (sbyte)car[a + 0x18]).Paint; // (reported from the car's record)
                }
                for (var at = 0x20; at <= 0x108; at += 8) Put64(car, a + at, PartId(U64(car, a + at), key, Say));
            }
            from.Slice(0x4B0, 0x50).CopyTo(car.AsSpan(0x468));
            for (var at = 0x468; at < 0x488; at += 8) Put64(car, at, PartId(U64(car, at), first, Say)); // wheels, by tyre kind
            var sheet = (int)U32(car, 0x488); // the sheet in use (func_00441248 doesn't check it)
            if (sheet is < 0 or > 2)
            {
                Say("bad-id", BadIds);
                Put32(car, 0x488, (uint)Math.Clamp(sheet, 0, 2));
            }
            if (count)
                foreach (var ((code, detail), text) in notes) Report.Add(code, text, detail);
            return (car, OilUsed(car.AsSpan(0x498, 0x20)));
        }

        ulong PartId(ulong id, uint? car, Action<string, string, string?> say)
        {
            if (id == None) return id;
            uint table = (uint)(id >> 32), key = (uint)id;
            if (table >= TableCount)
            {
                say("bad-id", BadIds, null);
                return None;
            }
            if (table == WheelTable && map.WheelNone.TryGetValue(key, out var wheel))
            {
                say("wheel-removed", "Cars had wheels with no model on either disc: they're on their stock ones", wheel);
                return None;
            }
            if (table == WheelTable && map.WheelOnly.Contains(key))
            {
                say("wheel-needs-disc", "Cars keep wheels only Spec II has: they need your Spec II disc set up in Z-tune, else they show as the car's own wheels", null);
                return id;
            }
            if (map.Part.TryGetValue(id, out var mine))
            {
                // no row without the disc, and then the game would build the car from another part's numbers
                if (!map.PartNeed.TryGetValue(mine, out var near)) return mine;
                say("part-needs-disc", "Parts Z-tune has only with your Spec II disc were changed to the nearest stage it always has", near.Name);
                return near.To;
            }
            if (!map.PartDrop.TryGetValue(id, out var name)) return id;
            if (car is { } c && map.Stock.TryGetValue(c, out var stock))
                foreach (var part in stock)
                    if (part >> 32 == table)
                    {
                        say("part-replaced", "Parts Z-tune doesn't have were replaced with the car's stock ones", name);
                        return part;
                    }
            say("part-removed", "Parts Z-tune doesn't have were taken off", name);
            return None;
        }

        // 768 result words, by the race's place in its disc's own table (func_00430E38)
        void RaceWords()
        {
            for (var i = 0; i < 768; i++) Put32(Out, 0x13AC0 + 4 * i, NoResult);
            for (var i = 0; i < 768; i++)
            {
                var word = U32(_in, 0x13B40 + 4 * i);
                // a licence passed by the cheat alone (gt4_cheat_licence_record, src/hal/cheats.cpp) is taken back without it
                if ((word & 15) == 1 && (word >> 4 & 15) == 12 && word >> 28 == 0xA)
                    Report.Add("licence-cheat", "Licence tests passed by the licence cheat need the cheat on in Z-tune too (cheats.ini)");
                if (map.Race.TryGetValue(i, out var mine)) Put32(Out, 0x13AC0 + 4 * mine, word);
                else if (word == NoResult) continue;
                else if (map.ModRace.TryGetValue(i, out var code))
                {
                    ModEvents[code] = word;
                    Report.Add("events-in-modevents",
                        "Results of Spec II's own events are kept in modevents.ini beside the save: they show with your Spec II disc, and don't count in the GT Mode totals");
                }
                else if (map.RaceLost.TryGetValue(i, out var lost))
                {
                    ModEvents[lost] = word;
                    Report.Add("events-lost", "Results of races Z-tune doesn't have (such as Spec II's missions 35 to 40) are kept in modevents.ini, but don't show or count in Z-tune");
                }
                else Report.Add("events-lost-row", "Result words in rows that hold no race were left out");
            }
            if (map.Count2.Any(i => (U32(_in, 0x13B40 + 4 * i) >> 4 & 15) == 0))
                Report.Add("completion", "Z-tune's GT Mode counts GT4's own races, and some events have more of them than in Spec II: the completion percentage and some event pages will show less done than Spec II did");
        }

        // 128 course records sorted by course (func_00433C10), then 4 machine test records; rows of 0x238 bytes
        void CourseRecords()
        {
            const int row = 0x238;
            var rows = new SortedDictionary<ulong, List<byte[]>>();
            var moved = new List<byte[]>();
            var empty = new List<byte[]>();
            for (var i = 0; i < 128; i++)
            {
                var r = _in.AsSpan(0x14740 + row * i, row).ToArray();
                var id = U64(r, 0);
                if (Good(id) != id) empty.Add(EmptyRecord()); // (a course that makes no sense: nothing to keep)
                else if (id == None) empty.Add(r);
                else if ((uint)(id >> 32) == CourseTable && map.Course.ContainsKey((uint)id)) moved.Add(r);
                else
                {
                    if (!rows.TryGetValue(id, out var same)) rows[id] = same = [];
                    same.Add(r);
                    if (id == ((ulong)CourseTable << 32 | 177) && HasTime(r))
                        Report.Add("course-needs-disc", "Records on the Valencia time trial course show only with your Spec II disc set up in Z-tune");
                }
            }
            // Spec II's time trial courses that GT4 hasn't: their records go to the course itself, if it has no time there
            foreach (var r in moved)
            {
                // the nine bytes from 0x228: the B-spec driver's knowledge of the course, the best A-spec points
                if (!HasTime(r) && !r.AsSpan(0x228, 9).ContainsAnyExcept((byte)0)) continue;
                var id = (ulong)CourseTable << 32 | map.Course[(uint)U64(r, 0)];
                rows.TryGetValue(id, out var there);
                if (there != null && there.Any(HasTime))
                {
                    Report.Add("lap-record-dropped", "Records of Spec II's time trial courses are left out where the course has its own");
                    continue;
                }
                Put64(r, 0, id);
                foreach (var old in there ?? [])
                    for (var b = 0x228; b <= 0x230; b++) r[b] = Math.Max(r[b], old[b]);
                rows[id] = [r];
                Report.Add("lap-record-moved", "Records of Spec II's time trial courses moved to the course itself");
            }
            var n = 0;
            foreach (var r in rows.Values.SelectMany(x => x).Concat(empty).Take(128)) r.CopyTo(Out, 0x146C0 + row * n++);
            var fresh = EmptyRecord();
            while (n < 128) fresh.CopyTo(Out, 0x146C0 + row * n++);
            _in.AsSpan(0x26340, 4 * row).CopyTo(Out.AsSpan(0x262C0));
            for (var i = 0; i < 4; i++) Put64(Out, 0x262C0 + row * i, Good(U64(Out, 0x262C0 + row * i)));
            for (var i = 0; i < 132; i++) // the car of each of a row's 10 times
                for (var k = 0; k < 10; k++)
                {
                    var at = (i < 128 ? 0x146C0 + row * i : 0x262C0 + row * (i - 128)) + 8 + 0x30 * k + 8;
                    Put64(Out, at, CarNoted(Good(U64(Out, at))));
                }
        }

        static bool HasTime(byte[] record)
        {
            for (var k = 0; k < 10; k++)
                if (U32(record, 8 + 0x30 * k) != NoTime)
                    return true;
            return false;
        }

        // a record with no course yet (func_00432EB8)
        static byte[] EmptyRecord()
        {
            var r = new byte[0x238];
            Put64(r, 0, None);
            for (var k = 0; k < 10; k++)
            {
                var e = 8 + 0x30 * k;
                Put32(r, e, NoTime);
                Put64(r, e + 8, None);
                "--------"u8.CopyTo(r.AsSpan(e + 0x10));
            }
            for (var k = 0; k < 16; k++) Put32(r, 0x1E8 + 4 * k, NoTime);
            return r;
        }

        // 125 licence records of 0x1F8 bytes, by the label's number (func_004323D0): the same on both sides
        void Licences()
        {
            _in.AsSpan(0x26C20, 0xF618).CopyTo(Out.AsSpan(0x26BA0));
            for (var i = 119; i < 125; i++)
                for (var k = 0; k < 10; k++)
                    if (U32(_in, 0x26C20 + 0x1F8 * i + 0x2C * k) != NoTime)
                    {
                        Report.Add("mission-35", "Times of Spec II's missions 35 to 40 are kept in the save, but Z-tune has no such missions");
                        break;
                    }
        }

        // the cars and courses made available: two sorted lists, searched by halves (func_0042EA80)
        void Available()
        {
            var cars = new SortedSet<ulong>(map.CarList.Select(k => (ulong)k));
            for (var i = 0; i < 1024; i++)
            {
                var id = Good(U64(_in, 0x36240 + 8 * i));
                if (id != None) cars.Add(CarNoted(id));
            }
            var courses = new SortedSet<ulong>();
            for (var i = 0; i < 128; i++)
            {
                var id = Good(U64(_in, 0x38240 + 8 * i));
                if (id == None) continue;
                // (table 0: a course id an older build cut to its key, which GT4 still finds by func_0042EAE8's retry)
                if ((uint)(id >> 32) is 0 or CourseTable && map.Course.ContainsKey((uint)id))
                    Report.Add("course-dropped", "Spec II's time trial courses were taken off the course list");
                else courses.Add(id);
            }
            WriteList(0x361C0, cars, 1024);
            WriteList(0x381C0, courses, 128);
            Put32(Out, 0x385C0, U32(_in, 0x38640));
        }

        void WriteList(int at, SortedSet<ulong> ids, int size)
        {
            var i = 0;
            foreach (var id in ids.Take(size)) Put64(Out, at + 8 * i++, id);
            while (i < size) Put64(Out, at + 8 * i++, None);
            if (ids.Count > size) Report.Add("list-full", "More cars or courses than GT4's lists hold were left off", count: ids.Count - size);
        }

        // capacity, count, 32 ids (func_004303F8)
        void Favourites(int from, int to, bool courses)
        {
            var count = Math.Clamp((int)U32(_in, from + 4), 0, 32);
            var ids = new List<ulong>();
            for (var i = 0; i < count; i++)
            {
                var id = Good(U64(_in, from + 8 + 8 * i));
                if (!courses) id = CarNoted(id);
                else if (id != None && map.Course.TryGetValue((uint)id, out var course))
                {
                    id = (ulong)CourseTable << 32 | course;
                    Report.Add("favourite-course", "Favourite Spec II time trial courses became the course itself");
                }
                if (courses && id != None && ((uint)(id >> 32) is not (0 or CourseTable) || !map.ArcCourse.Contains((uint)id)))
                {
                    Report.Add("favourite-course-dropped", "A favourite course Z-tune's Arcade doesn't have (Spec II's Valencia time trial) was taken off the list");
                    id = None;
                }
                if (id != None && !ids.Contains(id)) ids.Add(id);
            }
            if (ids.Count > 30) ids.RemoveRange(30, ids.Count - 30);
            if (courses && count > 0 && ids.Count == 0) _noFavourites = true;
            Put32(Out, to, 30);
            Put32(Out, to + 4, (uint)ids.Count);
            for (var i = 0; i < 32; i++) Put64(Out, to + 8 + 8 * i, i < ids.Count ? ids[i] : None);
        }

        // the prize cars had: one bit a row of the disc's prize list, 0x364 and up the timed ones (func_00439D98)
        void Presents()
        {
            bool Had(int bit) => (U32(_in, 0x38870 + 4 * (bit >> 5)) >> (bit & 31) & 1) != 0;
            void Set(int bit) => Put32(Out, 0x387F0 + 4 * (bit >> 5), U32(Out, 0x387F0 + 4 * (bit >> 5)) | 1u << (bit & 31));
            for (var bit = 0; bit < 29 * 32; bit++)
            {
                if (!Had(bit)) continue;
                if (map.Present.TryGetValue(bit, out var mine)) Set(mine);
                else if (bit is not (164 or 165))
                    Report.Add("prizes-lost", "Prize flags with no place in GT4 were left out (the cars stay in your garage)");
            }
            if (Had(164) && Had(165)) Set(164); // missions 1 to 5 and 6 to 10: one prize in GT4, missions 1 to 10
        }

        // a championship in progress: its code, the round, six drivers of 16 bytes (func_00119BD8)
        void Championship()
        {
            const int from = 0x388F0, to = 0x38870;
            var label = Text(_in.AsSpan(from, 0x20));
            var live = _in[from + 0x20] != 0;
            var mine = label;
            if ((label.Length != 0 || live)
                && (!map.RaceName.TryGetValue(label, out mine!) || map.SeriesLen.Contains(label) || mine.Length >= 0x20))
            {
                if (live) Report.Add("championship-cleared", "A championship in progress couldn't be carried over: start it again");
                return;
            }
            _in.AsSpan(from, 0x88).CopyTo(Out.AsSpan(to));
            if (mine != label)
            {
                Out.AsSpan(to, 0x20).Clear();
                Encoding.ASCII.GetBytes(mine).CopyTo(Out, to);
            }
            Resume = live;
            var rivals = false;
            for (var k = 0; k < 6; k++) // the player's car, then five opponents' ids
            {
                var at = to + 0x28 + 16 * k;
                var id = Good(U64(Out, at));
                if (map.SpecKey(id) is { } car) Put32(Out, at + 8, (uint)NotePaint(car, (int)U32(Out, at + 8)));
                // Spec II's own tuned rival: Z-tune copies its row from the disc under the same key (func_00444690)
                var rival = k > 0 && id != None && (uint)(id >> 32) == EnemyTable && map.Rival.Contains((uint)id);
                rivals |= rival;
                Put64(Out, at, rival ? id : CarNoted(id));
            }
            if (rivals && live)
                Report.Add("rivals-need-disc", "The championship in progress keeps Spec II's own tuned rivals: they need your Spec II disc set up in Z-tune, else other cars take their places");
            if (live && U32(_in, 0x39D54) > 1)
                Report.Add("championship-laps", "The championship in progress ran on Spec II's lap multiplier: set Z-tune's to match before going on");
        }

        // used cars bought this week, by their place in the disc's own lot lists, which differ (func_0043B690)
        void UsedCars()
        {
            Put32(Out, 0x38920, U32(_in, 0x389A0)); // the week
            if (_in.AsSpan(0x38980, 0x20).ContainsAnyExcept((byte)0))
                Report.Add("used-cars", "Used cars bought this week may be offered again");
        }

        // the options (func_004374A8) and the menu position after them
        void OptionsSection()
        {
            const int b = 0x389B0, r = 0x38930;
            var flags = U32(_in, b + 0x1140); // bit 0x80: Spec II's saved automatic or manual
            Put32(Out, r, 0x11C0);            // the block's size
            _in.AsSpan(b + 4, 0x10F0).CopyTo(Out.AsSpan(r + 4));
            Out.AsSpan(r + 0x10D4, 8).Clear(); // run_with_enemies, license_transmission_MT: the beta keeps other things there
            _in.AsSpan(b + 0x10FC, 0xA8).CopyTo(Out.AsSpan(r + 0x10F4)); // (past two words only the beta has)
            _in.AsSpan(b + 0x1230, 0x43C).CopyTo(Out.AsSpan(r + 0x11C0)); // zone, controllers, LAN, network, event, logger

            // what Spec II reuses gets GT4's value in a new save
            Put32(Out, r + 0x10AC, 1);                                     // narration (Spec II: intro seen)
            Put32(Out, r + 0x10C0, (flags & 0x80) != 0 ? 1u : 0u);         // automatic_gear: the choice Spec II saved
            Put32(Out, r + 0x1138, U32(Out, r + 0x1138) | 0x80);           // race_display_car_name
            Put32(Out, r + 0x1334, 1);                                     // LAN_auto_machine_num (Spec II: lap multiplier)
            if (U32(Out, r + 0x10F4) == 0) Put32(Out, r + 0x10F4, 2);      // split_race_laps
            if (U32(Out, r + 0x1154) != 0) // special_arcade_tuner: any takes GT Mode off GT4's title page
            {
                Put32(Out, r + 0x1154, 0);
                Report.Add("options-dropped", "The arcade tuner setting was cleared: with one, GT4 has no Gran Turismo Mode");
            }
            if (U32(Out, r + 0x11C0) != 2) // game zone: US, the disc's only car list and scripts
            {
                Put32(Out, r + 0x11C0, 2);
                Report.Add("game-zone", "The game zone setting wasn't the US one: it was reset");
            }
            if (U32(Out, r + 4) != 1) // language: the only one the US disc has texts for
            {
                Put32(Out, r + 4, 1);
                Report.Add("language", "The language setting was one the US game has no texts for: it was reset");
            }
            if (_noFavourites) Put32(Out, r + 0x10E4, 0); // limit_favorite_course_only with no course left
            Resume &= U32(_in, 0x3A060) <= 0x100; // (a stack was saved)
            if (Resume) // project, page and menu stack: resuming the championship needs them (loadMenuStack)
                _in.AsSpan(0x3A020, 0x144).CopyTo(Out.AsSpan(r + 0x1600));
            else Put32(Out, r + 0x1600 + 0x40, uint.MaxValue);       // menus: no saved position (func_0042FB48)

            // professional controls, strict penalties, the licence test's line
            if (U32(_in, b + 0x10D4) != 0 || U32(_in, b + 0x10D8) != 0 || U32(_in, b + 0x10F4) != 0 || U32(_in, b + 0x10F8) != 1)
                Report.Add("options-dropped", "Settings GT4 doesn't have were left out");
            if (U32(_in, 0x39D54) > 1) Report.Add("lap-multiplier", "Spec II's lap multiplier isn't in a GT4 save: set Z-tune's in the launcher");
            Spec2Settings();
        }

        // Spec II's own settings, a string where the beta keeps the online entrance address: only its known form is read
        void Spec2Settings()
        {
            var text = Text(_in.AsSpan(0x39B54, 0x40));
            var m = Regex.Match(text, @"\Ar=(-?\d{1,4});o=(-?\d{1,4});u=(-?\d{1,4});t=(-?\d{1,4});as=(-?\d{1,4});so=(-?\d{1,4});vm=(-?\d{1,4});c=(-?\d{1,4});g=(-?\d{1,4});tm=(-?\d{1,4})\z",
                RegexOptions.CultureInvariant);
            if (!m.Success) return;
            var v = m.Groups.Values.Skip(1).Select(g => int.Parse(g.Value, CultureInfo.InvariantCulture)).ToArray();
            void Say(string detail) => Report.Add("spec2-settings", "Spec II settings aren't part of a GT4 save (Z-tune has its own)", detail);
            if (v[0] > 0 && (v[0] & 1) != 0) Say("random prize cars");
            if (v[0] > 0 && (v[0] & 2) != 0) Say("random tracks");
            if (v[1] != -1 || v[2] != -1 || v[3] != -1) Say("stability and traction overrides (cars keep the values set)");
            if (v[4] > 0) Say("A-spec point reward gifts already given");
            if (v[5] != 1) Say("owned cars not marked");
            if (v[6] != 1) Say("video mode");
            if (v[7] != 8) Say("race cameras");
            if (v[8] != -1) Say("gauge");
            if (v[9] != 2) Say("transmission volume");
        }
    }

    // how much of the oil is used, 0..100 (func_003437F0; a fresh engine's oil counts from -300000 to 6000000)
    static uint OilUsed(ReadOnlySpan<byte> wear)
    {
        if (wear[0x14] != 0) return 0; // a car that doesn't wear
        var v = BinaryPrimitives.ReadSingleLittleEndian(wear[8..]);
        if (v < 0.0f) v -= -300000.0f;
        var used = v / 6000000.0f;
        if (used > 1.0f) used = 1.0f;
        return used >= 0.0f ? (uint)(used * 100.0f + 0.5f) : 0;
    }

    static string Text(ReadOnlySpan<byte> field)
    {
        var end = field.IndexOf((byte)0);
        return Encoding.ASCII.GetString(end < 0 ? field : field[..end]);
    }

    static Summary Summarize(Source src, IdMap map)
    {
        var p = src.Payload;
        var cars = 0;
        for (var i = 0; i < 1000; i++)
            if ((U32(p, 0xB920 + 0x20 * i + 8) & 1) != 0)
                cars++;
        var riding = (int)U32(p, 0x13620);
        var key = riding is >= 0 and < 1000 ? map.SpecKey(U64(p, 0xB920 + 0x20 * riding)) : null;
        uint Word(int i) => U32(p, 0x13B40 + 4 * i);
        static int Score(uint word) => word == NoResult ? 0 : (int)(word >> 16 & 0xFF);
        var licences = 0;
        for (var i = 0; i < 768; i++)
            if ((Word(i) & 15) == 1 && (Word(i) >> 4 & 15) is >= 9 and <= 12) licences++; // gold, silver, bronze, passed
        // wins and points as each game's GT Mode totals them
        var won = map.Count2.Count(i => (Word(i) >> 4 & 15) == 0);
        var points = map.Count2.Sum(i => Score(Word(i)));
        var countZ = map.CountZ.ToHashSet();
        var mine = map.Race.Where(r => countZ.Contains(r.Value)).Sum(r => Score(Word(r.Key)));
        var laps = 0;
        for (var i = 0; i < 128; i++)
        {
            var row = 0x14740 + 0x238 * i;
            if (U64(p, row) == None) continue;
            for (var k = 0; k < 10; k++)
                if (U32(p, row + 8 + 0x30 * k) != NoTime)
                    laps++;
        }
        var money = (long)((ulong)U32(src.Index, 0) << 32 | U32(src.Index, 4));
        var days = (int)Math.Clamp((long)U32(p, 0xB914) - DayZero + 1, 0, int.MaxValue); // (a new game is on day 1)
        return new Summary(key, key is { } k2 ? map.CarName.GetValueOrDefault(k2) : null, money, cars, days, licences, won, laps, points, mine);
    }

    // ---------------------------------------------------------------- the output

    // the save folder's files and modevents.ini, by their paths under the card
    static List<(string Path, byte[] Bytes)> SaveFiles(Source src, Job job)
    {
        var files = new List<(string Name, byte[] Bytes)> { (Saves.Gt4Save, EncryptData(job.Out, src.Nonce)), ("garage", job.Garage), ("icon.sys", IconSys(src.IconSys)) };
        if (src.Icon != null) files.Add(("icon0.ico", src.Icon));
        else job.Report.Add("no-icon", "The Spec II save had no icon file, so the new one has none");
        // as the game writes it (src/hal/mod_events.cpp); specii: the single races' prize cars were already given
        var text = new StringBuilder("; Results of the mod events (the events folder), by race. Written with the game's saves.\r\n[results]\r\n");
        foreach (var (code, word) in job.ModEvents) text.Append(code).Append('=').Append(word.ToString("X8", CultureInfo.InvariantCulture)).Append("\r\n");
        text.Append("[prizes]\r\nspecii=1\r\n");
        return [.. files.Select(f => (Saves.Gt4Save + "/" + f.Name, f.Bytes)), (ModEventsName, new UTF8Encoding(false).GetBytes(text.ToString()))];
    }

    const string CantUse = "That folder can't be used for the new memory card.";

    static string OutputCard(string outCardDir)
    {
        string card;
        try { card = Real(outCardDir); }
        catch (Exception e) when (e is ArgumentException or NotSupportedException or IOException or UnauthorizedAccessException)
        {
            throw new SaveException(CantUse, e);
        }
        if (File.Exists(card)) throw new SaveException(CantUse);
        return card;
    }

    // the full path, through any links on the way
    static string Real(string path)
    {
        var full = Path.GetFullPath(path);
        var at = Path.GetPathRoot(full) ?? "";
        foreach (var part in full[at.Length..].Split(Path.DirectorySeparatorChar, StringSplitOptions.RemoveEmptyEntries))
        {
            at = Path.Combine(at, part);
            if (Directory.Exists(at) && new DirectoryInfo(at).ResolveLinkTarget(returnFinalTarget: true) is { } target) at = target.FullName;
        }
        return Path.TrimEndingDirectorySeparator(at);
    }

    // neither the Spec II save nor the card it is on is written into
    static void NotTheSource(string card, string given, string saveDir)
    {
        var how = OperatingSystem.IsWindows() || OperatingSystem.IsMacOS() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
        given = Real(given);
        saveDir = Real(saveDir);
        bool Inside(string folder) => card.Equals(folder, how) || card.StartsWith(Path.Combine(folder, "x")[..^1], how);
        var onCard = string.Equals(Path.GetFileName(saveDir), Saves.SpecIISave, StringComparison.OrdinalIgnoreCase) ? Path.GetDirectoryName(saveDir) : null;
        if (Inside(given) || Inside(saveDir) || (onCard != null && card.Equals(onCard, how)))
            throw new SaveException("The new save can't go into the Spec II save or its memory card.");
    }

    /// <summary>For the tests: called before each thing moves into the card.</summary>
    internal static Action<string>? Committing = null;

    // what is being made, and what is being replaced, lie on the card itself until the end
    const string Building = ".converting-", Aside = ".replaced-";

    static string? Entry(string card, string name) => Child(card, name, file: false) ?? Child(card, name, file: true);

    static void Move(string from, string to)
    {
        if (Directory.Exists(from)) Directory.Move(from, to);
        else File.Move(from, to);
    }

    static void Remove(string folder)
    {
        try
        {
            if (!Directory.Exists(folder)) return;
            foreach (var f in Directory.EnumerateFiles(folder, "*", SearchOption.AllDirectories)) File.SetAttributes(f, FileAttributes.Normal);
            Directory.Delete(folder, true);
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }

    // after a conversion that was cut off: its half-made files go, and anything it had moved aside and not replaced comes back
    static void Tidy(string card)
    {
        foreach (var d in Directory.GetDirectories(card))
        {
            var name = Path.GetFileName(d);
            if (name.StartsWith(Building, StringComparison.Ordinal)) Remove(d);
            if (!name.StartsWith(Aside, StringComparison.Ordinal)) continue;
            foreach (var old in Directory.GetFileSystemEntries(d))
                if (Entry(card, Path.GetFileName(old)) == null)
                    Move(old, Path.Combine(card, Path.GetFileName(old)));
            if (!Directory.EnumerateFileSystemEntries(d).Any()) Remove(d);
        }
    }

    // Everything is written beside its place first, then moved in; on any failure the card is as it was.
    internal static (string SaveDir, string ModEvents) Commit(string card, List<(string Path, byte[] Bytes)> save,
        List<(string Path, byte[] Bytes)> extras, bool overwrite, ReportList report)
    {
        static string Top(string path) => path.Split('/')[0];
        var fresh = new List<string>(); // folders made for the card itself
        for (var d = card; d != null && !Directory.Exists(d); d = Path.GetDirectoryName(d)) fresh.Add(d);
        try
        {
            Directory.CreateDirectory(card);
            Tidy(card);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
        {
            throw new SaveException(CantUse, e);
        }

        if (Child(card, Saves.Gt4Save, file: true) != null || Child(card, ModEventsName, file: false) != null)
            throw new SaveException(CantUse);
        if (!overwrite && Child(card, Saves.Gt4Save, file: false) != null)
            throw new SaveException("That memory card already holds a GT4 save: it isn't written over.");
        if (!overwrite && Child(card, ModEventsName, file: true) != null)
            throw new SaveException("That memory card already holds mod event results (modevents.ini): they aren't written over.");

        // the save first, modevents.ini last; another folder only where the card has none of that name
        var tops = new List<string> { Saves.Gt4Save };
        foreach (var top in extras.Select(f => Top(f.Path)).Distinct(StringComparer.OrdinalIgnoreCase))
        {
            if (top.Equals(Saves.Gt4Save, StringComparison.OrdinalIgnoreCase) || top.Equals(ModEventsName, StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("an extra file in the save's place: " + top);
            if (Entry(card, top) == null) tops.Add(top);
            else report.Add("card-has-file", "The card had these already, so they were left as they are", top);
        }
        tops.Add(ModEventsName);

        var id = Guid.NewGuid().ToString("N");
        string building = Path.Combine(card, Building + id), aside = Path.Combine(card, Aside + id);
        var moved = new List<(string From, string To)>();
        var done = false;
        try
        {
            Directory.CreateDirectory(building);
            foreach (var (path, bytes) in save.Concat(extras.Where(f => tops.Contains(Top(f.Path), StringComparer.OrdinalIgnoreCase))))
            {
                var parts = path.Split('/');
                if (parts.Any(p => p.Length == 0 || p is "." or ".." || p.AsSpan().ContainsAny('\\', ':')))
                    throw new InvalidOperationException("a path outside the card: " + path);
                var to = Path.Combine([building, .. parts]);
                Directory.CreateDirectory(Path.GetDirectoryName(to)!);
                using var file = new FileStream(to, FileMode.CreateNew, FileAccess.Write);
                file.Write(bytes);
                file.Flush(flushToDisk: true);
            }
            var saveDir = Child(card, Saves.Gt4Save, file: false) ?? Path.Combine(card, Saves.Gt4Save);
            var events = Child(card, ModEventsName, file: true) ?? Path.Combine(card, ModEventsName);
            foreach (var top in tops)
            {
                var target = top == Saves.Gt4Save ? saveDir : top == ModEventsName ? events : Path.Combine(card, top);
                if (Entry(card, top) != null)
                {
                    Directory.CreateDirectory(aside);
                    Move(target, Path.Combine(aside, top));
                    moved.Add((target, Path.Combine(aside, top)));
                }
                Committing?.Invoke(top);
                var staged = Path.Combine(building, top);
                Move(staged, target);
                moved.Add((staged, target));
            }
            done = true;
            return (saveDir, events);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            var undone = Undo();
            throw new SaveException((undone ? "The new save couldn't be written, and the memory card is as it was: "
                : $"The new save couldn't be written. What was on the card before is in its folder {Aside + id}: ") + e.Message, e);
        }
        catch
        {
            Undo();
            throw;
        }
        finally
        {
            Remove(building);
            if (done) Remove(aside);
            else
                try
                {
                    if (Directory.Exists(aside) && !Directory.EnumerateFileSystemEntries(aside).Any()) Directory.Delete(aside);
                    foreach (var d in fresh)
                        if (Directory.Exists(d) && !Directory.EnumerateFileSystemEntries(d).Any())
                            Directory.Delete(d);
                }
                catch (IOException) { }
                catch (UnauthorizedAccessException) { }
        }

        bool Undo()
        {
            var all = true;
            for (var i = moved.Count - 1; i >= 0; i--)
                try { Move(moved[i].To, moved[i].From); }
                catch (IOException) { all = false; }
                catch (UnauthorizedAccessException) { all = false; }
            moved.Clear();
            return all;
        }
    }

    // the card's title and look, GT4's: the line break, the background, "GRAN TURISMO 4" / "Game data" in Shift-JIS
    static readonly byte[] Title = System.Convert.FromHexString(
        "826682718260826D814082738274827182688272826C826E8140825382668281828D8285814082848281829482810000000000000000000000000000000000000000000000");

    static byte[] IconSys(byte[]? source)
    {
        var icon = source is { Length: 964 } ? (byte[])source.Clone() : PlainIconSys();
        BinaryPrimitives.WriteUInt16LittleEndian(icon.AsSpan(6), 28);
        Put32(icon, 0x0C, 128);
        for (var i = 0; i < 16; i++) Put32(icon, 0x10 + 4 * i, i % 4 == 3 ? 255u : 76u);
        Title.AsSpan(0, 68).CopyTo(icon.AsSpan(0xC0));
        return icon;
    }

    // for a folder without one: GT4's lights and its three icon names
    static byte[] PlainIconSys()
    {
        var icon = new byte[964];
        "PS2D"u8.CopyTo(icon);
        float[] light = [0, -0.70710677f, -0.70710677f, 1, 0.5f, -0.5f, -0.70710677f, 1, -0.5f, -0.5f, -0.70710677f, 1,
            0.25f, 0.25f, 0.25f, 1, 0.25f, 0.25f, 0.25f, 1, 0.25f, 0.25f, 0.25f, 1, 25 / 255f, 25 / 255f, 25 / 255f, 1];
        for (var i = 0; i < light.Length; i++) BinaryPrimitives.WriteSingleLittleEndian(icon.AsSpan(0x50 + 4 * i), light[i]);
        foreach (var at in new[] { 0x104, 0x144, 0x184 }) "icon0.ico"u8.CopyTo(icon.AsSpan(at));
        return icon;
    }

    // ---------------------------------------------------------------- the ciphers
    // Both games use the same ones (func_001D4D10, func_001CB900, func_001CEAA8), but for the beta's generator below.

    static uint U32(ReadOnlySpan<byte> b, int at) => BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
    static ulong U64(ReadOnlySpan<byte> b, int at) => BinaryPrimitives.ReadUInt64LittleEndian(b[at..]);
    static void Put32(Span<byte> b, int at, uint v) => BinaryPrimitives.WriteUInt32LittleEndian(b[at..], v);
    static void Put64(Span<byte> b, int at, ulong v) => BinaryPrimitives.WriteUInt64LittleEndian(b[at..], v);

    static readonly uint[] CrcTable = Enumerable.Range(0, 256).Select(i =>
    {
        var c = (uint)i;
        for (var k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320 ^ c >> 1 : c >> 1;
        return c;
    }).ToArray();

    internal static uint Crc32(ReadOnlySpan<byte> data)
    {
        var c = uint.MaxValue;
        foreach (var b in data) c = CrcTable[(byte)(c ^ b)] ^ c >> 8;
        return ~c;
    }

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

    // the games' second generator. The beta passes each byte through a table (its 0x52E318), which turns its bits around
    static readonly byte[] Reversed = Enumerable.Range(0, 256).Select(i =>
    {
        var r = 0;
        for (var k = 0; k < 8; k++) r |= (i >> k & 1) << (7 - k);
        return (byte)r;
    }).ToArray();

    struct Lcg(uint seed, bool beta)
    {
        uint _v = seed;

        public uint Next()
        {
            _v = _v * 17 + 17;
            if (!beta) return _v ^ BitOperations.RotateLeft(_v, 16);
            var y = (uint)(Reversed[(byte)_v] | Reversed[(byte)(_v >> 8)] << 8 | Reversed[(byte)(_v >> 16)] << 16 | Reversed[(byte)(_v >> 24)] << 24);
            return y ^ BitOperations.RotateLeft(y * 257 + 257, 16);
        }
    }

    // GAMEDATA: two words are moved to places a fraction of the way into the file (0x1.161910p-3 and 0x1.4f49cep-1)
    static readonly float MixLow = BitConverter.Int32BitsToSingle(0x3E0B0C88), MixHigh = BitConverter.Int32BitsToSingle(0x3F27A4E7);

    static void Mix(byte[] d, int at, int span, float f)
    {
        var other = at + (int)((double)f * (span - 4));
        for (var i = 0; i < 4; i++) (d[at + i], d[other + i]) = (d[other + i], d[at + i]);
    }

    /// <summary>Null if the checksum is wrong. The same cipher in both games but for the generator.</summary>
    internal static (byte[] Payload, uint Nonce)? DecryptData(byte[] file, bool beta = true)
    {
        var d = (byte[])file.Clone();
        var n = d.Length;
        Mix(d, 0, n, MixHigh);
        Mix(d, 4, n - 4, MixLow);
        uint k0 = U32(d, 0), k4 = U32(d, 4);
        var mt = new Mt(k4 + k0);
        var lcg = new Lcg(k4 ^ k0, beta);
        var p = new byte[n - 8];
        for (var i = 0; i < p.Length; i += 4) Put32(p, i, (U32(d, 8 + i) + lcg.Next()) ^ mt.Next());
        return Crc32(p) == k4 ? (p, k0) : null;
    }

    internal static byte[] EncryptData(byte[] payload, uint nonce, bool beta = false)
    {
        var n = payload.Length + 8;
        var k4 = Crc32(payload);
        var mt = new Mt(k4 + nonce);
        var lcg = new Lcg(k4 ^ nonce, beta);
        var d = new byte[n];
        Put32(d, 0, nonce);
        Put32(d, 4, k4);
        for (var i = 0; i < payload.Length; i += 4) Put32(d, 8 + i, (U32(payload, i) ^ mt.Next()) - lcg.Next());
        Mix(d, 4, n - 4, MixLow);
        Mix(d, 0, n, MixHigh);
        return d;
    }

    // ---- the shuffles. Their draws: j = (u32 as float / 2^32) * (k + 1), cut to an integer. The float is the draw
    // rounded as the game's build does it (func_00579548), the product the EE's (func_005D2818, 005D2900).

    /// <summary>Z-tune (to nearest, the EE's multiply), a PS2 or an EE-exact build (cut to 24 bits), PCSX2 (cut, the exact
    /// product).</summary>
    internal enum Draw { Ztune, Ps2, Pcsx2 }

    static readonly Draw[] Draws = [Draw.Ztune, Draw.Ps2, Draw.Pcsx2]; // what a block written here reads the same under

    /// <summary>The integer up to n that the word y gives.</summary>
    internal static int Target(uint y, int n, Draw rule)
    {
        ulong v = y;
        var d = BitOperations.Log2(y) + 1 - 24; // the draw as a float keeps 24 bits
        if (d > 0)
        {
            if (rule == Draw.Ztune) v += (1UL << d - 1) - 1 + (v >> d & 1);
            v = v >> d << d;
        }
        var p = v * (ulong)n;
        var j = p >> 32;
        // (only a product this close above an integer can be taken below it)
        if (rule != Draw.Pcsx2 && (uint)p < 0x40000 && j != 0)
        {
            int e = BitOperations.Log2(v), ln = BitOperations.Log2((uint)n);
            uint a = (uint)(e >= 23 ? v >> e - 23 : v << 23 - e), b = (uint)n << 23 - ln;
            j = ((ulong)a * b - (BoothShort(a, b) ? 0x8000UL : 0)) >> 78 - e - ln;
        }
        return (int)Math.Min(j, (ulong)n);
    }

    // whether the EE's multiplier takes 2^15 off the product of two 24-bit mantissas (game_native.c ee_mul_mant)
    static bool BoothShort(uint a, uint b)
    {
        Span<uint> m = [0, a, a, a + a, ~(a + a), ~a, ~a, 0];
        var x = b;
        uint T(int k) => x >> 2 * k - 1 & 7;
        static uint Neg(uint t) => t is 4 or 5 or 6 ? 1u : 0;
        static uint Lo(uint p, uint q, uint r) => p ^ q ^ r;
        static uint Hi(uint p, uint q, uint r) => ((p ^ q) & r | p & q) << 1;
        uint d0 = m[(int)(b << 1 & 7)], d1 = m[(int)T(1)] << 2, d2 = m[(int)T(2)] << 4, d3 = m[(int)T(3)] << 6;
        uint d4 = m[(int)T(4)] << 8 & ~0x7FFu, d5 = m[(int)T(5)] << 10, d6 = m[(int)T(6)] << 12;
        var d7 = m[(int)T(7)] << 14 | (d5 & 0x400) + (Neg(T(5)) << 10);
        uint l0 = Lo(d1, d2, d3), h0 = Hi(d1, d2, d3);
        uint l1 = Lo(d4, d5 & ~0xFFFu, d6), h1 = Hi(d4, d5 & ~0xFFFu, d6) | Neg(T(6)) << 12 | d5 & 0x800;
        uint l2 = Lo(d0, l0, h0), h2 = Hi(d0, l0, h0);
        uint l3 = Lo(d7, l1, h1), h3 = Hi(d7, l1, h1);
        uint l4 = Lo(h2, l3, h3), h4 = Hi(h2, l3, h3);
        uint l5 = Lo(l2, l4, h4), h5 = Hi(l2, l4, h4) + (Neg(T(7)) << 14);
        return ((l5 ^ h5 ^ (uint)((ulong)a * b)) & 0x8000) != 0;
    }

    /// <summary>For the game's shuffle of n things keyed by MT(seed): the j each k (from n - 1 down) is swapped with.</summary>
    internal static int[] Targets(uint seed, int n, Draw rule)
    {
        var mt = new Mt(seed);
        var other = new int[n];
        for (var k = n - 1; k > 0; k--) other[k] = Math.Min(Target(mt.Next(), k + 1, rule), n - 1);
        return other;
    }

    /// <summary>The pairs of places that must hold equal things before the shuffle for every rule to give one block.</summary>
    internal static List<(int A, int B)> MustAgree(uint seed, int n)
    {
        int[] Places(Draw rule)
        {
            var other = Targets(seed, n, rule);
            var at = new int[n]; // at[i]: where the thing now at i came from
            for (var i = 0; i < n; i++) at[i] = i;
            for (var k = n - 1; k > 0; k--) (at[k], at[other[k]]) = (at[other[k]], at[k]);
            return at;
        }
        var first = Places(Draws[0]);
        var pairs = new List<(int, int)>();
        foreach (var rule in Draws[1..])
        {
            var places = Places(rule);
            for (var i = 0; i < n; i++)
                if (places[i] != first[i])
                    pairs.Add((first[i], places[i]));
        }
        return pairs;
    }

    static bool Agree(byte[] block, List<(int A, int B)> pairs) =>
        pairs.TrueForAll(p => (block[p.A >> 3] >> (p.A & 7) & 1) == (block[p.B >> 3] >> (p.B & 7) & 1));

    // every bit of a block changes places: swaps (k, j) for k from the last bit down
    internal static void Shuffle(byte[] block, uint seed, bool undo, Draw rule = Draw.Ztune)
    {
        var bits = block.Length * 8;
        var other = Targets(seed, bits, rule);
        for (var n = 1; n < bits; n++)
        {
            var k = undo ? n : bits - n;
            var j = other[k];
            if (((block[k >> 3] >> (k & 7) ^ block[j >> 3] >> (j & 7)) & 1) == 0) continue;
            block[k >> 3] ^= (byte)(1 << (k & 7));
            block[j >> 3] ^= (byte)(1 << (j & 7));
        }
    }

    // whichever build wrote a block, its checksum or key says when it was read right
    static Draw[] ReadOrder(bool beta) => beta ? [Draw.Ps2, Draw.Pcsx2, Draw.Ztune] : Draws;

    // the 0x40 bytes at the head of `garage` (func_001CB900 / 001CB9B8)
    internal static byte[] DecryptIndex(byte[] block, uint key, bool beta)
    {
        var lcg = new Lcg(key, beta);
        uint r0 = lcg.Next(), r1 = lcg.Next();
        byte[]? first = null;
        foreach (var rule in ReadOrder(beta))
        {
            var d = (byte[])block.Clone();
            Shuffle(d, r1, undo: true, rule);
            var t = U32(d, 0x3C) ^ r0;
            Put32(d, 0x3C, t);
            var mt = new Mt(key + t);
            for (var i = 0; i < 0x3C; i++) d[i] ^= (byte)mt.Next();
            if (U32(d, 0x38) == key) return d;
            first ??= d;
        }
        return first!;
    }

    // the block before its shuffle
    static byte[] IndexBody(byte[] plain, uint key, uint stamp, uint r0)
    {
        var d = (byte[])plain.Clone();
        var mt = new Mt(key + stamp);
        for (var i = 0; i < 0x3C; i++) d[i] ^= (byte)mt.Next();
        Put32(d, 0x3C, stamp ^ r0);
        return d;
    }

    internal static byte[] EncryptIndex(byte[] plain, uint key, bool beta)
    {
        var lcg = new Lcg(key, beta);
        uint r0 = lcg.Next(), r1 = lcg.Next();
        var d = IndexBody(plain, key, U32(plain, 0x3C), r0);
        Shuffle(d, r1, undo: false, beta ? Draw.Ps2 : Draw.Ztune);
        return d;
    }

    /// <summary>Z-tune's index block that every build reads: the stamp counts up from the save's until it does.</summary>
    internal static byte[] EncryptIndexForAll(byte[] plain, uint key)
    {
        var lcg = new Lcg(key, beta: false);
        uint r0 = lcg.Next(), r1 = lcg.Next();
        var pairs = MustAgree(r1, 0x40 * 8);
        for (var stamp = U32(plain, 0x3C); ; stamp++)
        {
            var d = IndexBody(plain, key, stamp, r0);
            if (stamp == 0 || !Agree(d, pairs)) continue;
            Shuffle(d, r1, undo: false);
            return d;
        }
    }

    // a car's slot in `garage`: seed, checksum of the car, the car (func_001CEAA8 / 001CEEC0)
    internal static (byte[] Plain, uint Seed, uint Check) DecryptSlot(byte[] slot, uint key, int index, bool beta)
    {
        (byte[] Plain, uint Seed, uint Check)? first = null;
        foreach (var rule in ReadOrder(beta))
        {
            var d = (byte[])slot.Clone();
            Shuffle(d, key + (uint)index, undo: true, rule);
            uint seed = U32(d, 0), check = U32(d, 4);
            var mt = new Mt(key ^ seed);
            var lcg = new Lcg(check, beta);
            var p = new byte[d.Length - 8];
            for (var i = 0; i < p.Length; i += 4) Put32(p, i, (U32(d, 8 + i) + lcg.Next()) ^ mt.Next());
            if (Crc32(p.AsSpan(0, beta ? BetaCar : RetailCar)) == check) return (p, seed, check);
            first ??= (p, seed, check);
        }
        return first!.Value;
    }

    // the slot before its shuffle
    static byte[] SlotBody(byte[] plain, uint key, uint seed, uint check, bool beta)
    {
        var mt = new Mt(key ^ seed);
        var lcg = new Lcg(check, beta);
        var d = new byte[plain.Length + 8];
        Put32(d, 0, seed);
        Put32(d, 4, check);
        for (var i = 0; i < plain.Length; i += 4) Put32(d, 8 + i, (U32(plain, i) ^ mt.Next()) - lcg.Next());
        return d;
    }

    internal static byte[] EncryptSlot(byte[] plain, uint key, int index, uint seed, int carSize, bool beta)
    {
        var check = Crc32(plain.AsSpan(0, carSize)); // (the checksum covers the car alone)
        var d = SlotBody(plain, key, seed, check, beta);
        Shuffle(d, key + (uint)index, undo: false, beta ? Draw.Ps2 : Draw.Ztune);
        return d;
    }

    /// <summary>Z-tune's slot that every build reads: the seed counts up from the one given until it does.</summary>
    internal static byte[] EncryptSlotForAll(byte[] plain, uint key, int index, uint seed, int carSize)
    {
        var check = Crc32(plain.AsSpan(0, carSize));
        var pairs = MustAgree(key + (uint)index, (plain.Length + 8) * 8);
        for (; ; seed++)
        {
            var d = SlotBody(plain, key, seed, check, beta: false);
            if (!Agree(d, pairs)) continue;
            Shuffle(d, key + (uint)index, undo: false);
            return d;
        }
    }
}
