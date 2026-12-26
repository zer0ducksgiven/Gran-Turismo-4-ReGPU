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
        /// <summary>Write over a GT4 save (and modevents.ini) already in the output card.</summary>
        public bool Overwrite { get; init; }
        /// <summary>The player's Spec II disc is set up in Z-tune: what needs it stays as it is, with nothing to report.</summary>
        public bool SpecIIImage { get; init; }
    }

    /// <summary>A line for the player. Kind: "do" (they must or can do something), "lost" (something isn't in Z-tune) or
    /// "changed" (kept in another form). Count: how many of something they know (cars, tracks, races), 0 where that means
    /// nothing. Items: the names, all of them.</summary>
    public sealed record Note(string Code, string Kind, string Text, int Count, IReadOnlyList<string> Items);

    /// <summary>What a save holds. CarKey is the car driven (its key on the Spec II disc), Car its name ("" for none, or a
    /// car the map doesn't know). The A-spec points are as Spec II totals them, and as GT Mode in Z-tune will. UsesZtune:
    /// the converted save holds something only Z-tune has.</summary>
    public sealed record Summary(uint? CarKey, string Car, long Credits, int Cars, int Days, int LicencesPassed, int RacesWon,
        int LapRecords, int ASpecPoints, int ASpecPointsZTune, bool UsesZtune);

    public sealed record Result(string SaveDir, string ModEvents, Summary Summary, IReadOnlyList<Note> Report);

    /// <summary>The message is for the player.</summary>
    public sealed class SaveException(string message, Exception? inner = null) : Exception(message, inner);

    const string MapResource = "specii_save_map.tsv";
    const string ModEventsName = "modevents.ini";
    const ulong None = ulong.MaxValue;
    internal const uint Magic = 0xFF60BAD3, NoTime = 0x157529FF, NoResult = 0x0000FFF0;
    const uint NoRace = 0xFFFFFFF0; // a RACE key neither disc has (the map's racekey rows)
    const uint ValenciaCourse = 177; // Spec II's time trial course that Z-tune has, with the disc
    internal const int DayZero = 2453462; // the diary's first day, 2005-04-02 (func_0042F4F0)
    static readonly Lazy<IdMap> CachedMap = new(IdMap.Load);
    internal static IdMap SharedMap => CachedMap.Value;

    // table numbers of the 64-bit ids, table << 32 | row key (retail D_006234B0, the same list in the beta)
    const uint CarTable = 0, WheelTable = 29, CourseTable = 34, RaceTable = 35, EnemyTable = 38, VariationTable = 42, TableCount = 43;

    // file and payload sizes; "game" is what the payload's header covers (func_0043AA00, beta 0x316A68)
    internal const int BetaFile = 237952, BetaPayload = 0x3A178, BetaGame = 0x3A170, BetaSlot = 0x540, BetaCar = 0x500;
    internal const int RetailFile = 237760, RetailPayload = 0x3A0B8, RetailGame = 0x3A080, RetailSlot = 0x500, RetailCar = 0x4C0;
    internal const int BetaGarage = 0x40 + 1000 * BetaSlot, RetailGarage = 0x40 + 1000 * RetailSlot;
    const int CarData = 0x4B8; // retail's packed car (func_0043E098); the rest of RetailCar is zero

    // ---------------------------------------------------------------- the entry points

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
        foreach (var n in photos?.Report ?? []) job.Report.Add(n);
        StaysBehind(photos, job.Report);
        var summary = Summarize(src, map, job, options);
        Totals(src, map, summary, job.Report);
        var more = (photos?.Files ?? []).Select(f => (f.Path, f.Bytes)).ToList();
        var (saveDir, modEvents) = Commit(card, files, more, options.Overwrite, job.Report);
        return new Result(saveDir, modEvents, summary, job.Report.Notes(options.SpecIIImage));
    });

    // replays and ghosts are another stream version in GT4 (func_0044D140), so they and their play list stay
    static void StaysBehind(SpecIIPhotos.Result? card, ReportList report)
    {
        if (card == null)
        {
            report.Add("card-not-read");
            return;
        }
        var replays = card.Replays + card.DemoReplays;
        if (replays > 0) report.Add("stays-behind", "Replays", n: replays);
        if (card.Ghosts > 0) report.Add("stays-behind", "Ghosts", n: card.Ghosts);
        if (card.ReplayLists > 0) report.Add("stays-behind", "Replay play list", n: 0);
    }

    // where the two games' GT Mode totals come out differently
    static void Totals(Source src, IdMap map, Summary summary, ReportList report)
    {
        static string N(int n) => n.ToString("N0", CultureInfo.InvariantCulture);
        bool Won(int i) => (U32(src.Payload, 0x13B40 + 4 * i) >> 4 & 15) == 0;
        var countZ = map.CountZ.ToHashSet();
        long won = map.Count2.Count(Won), mine = map.Race.Count(r => countZ.Contains(r.Value) && Won(r.Key));
        if (won * map.CountZ.Count != mine * map.Count2.Count) report.Add("completion");
        if (summary.ASpecPoints != summary.ASpecPointsZTune)
            report.Add("aspec", text: $"Your A-spec points will show as {N(summary.ASpecPointsZTune)} instead of {N(summary.ASpecPoints)}: "
                + "Z-tune counts some different races.");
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
        public readonly Dictionary<uint, uint> Car = [], Enemy = [], DiaryCar = [], Course = [], RaceKey = [], SpecCar = [];
        public readonly Dictionary<uint, string> CarName = [], CourseName = [], RaceKeyLabel = [];
        public readonly Dictionary<string, string> RaceTitle = new(StringComparer.Ordinal); // a race label's event, as shown
        public readonly Dictionary<uint, int> Colour = [], PaintCount = [];
        public readonly Dictionary<ulong, ulong> Part = [], PartNeed = []; // (PartNeed: ids that need the disc)
        public readonly HashSet<ulong> PartDrop = [], ZOnly = [];          // (ZOnly: parts GT4's disc hasn't)
        public readonly HashSet<uint> NeedsDisc = [], WheelNone = [], Rival = [];
        public readonly Dictionary<uint, List<ulong>> Stock = [];
        public readonly HashSet<uint> WheelOnly = [], CarList = [];
        public readonly HashSet<uint> ArcCourse = [], SpecCars = []; // the Arcade's courses; Spec II 1.10's cars
        public readonly List<int> Count2 = [], CountZ = [];          // the result words each game's GT Mode totals
        public readonly Dictionary<int, int> Race = [], Present = [];
        public readonly HashSet<int> PrizeDiff = [];
        public readonly Dictionary<int, string> ModRace = [];
        public readonly Dictionary<int, string> RaceLost = [];
        public readonly Dictionary<string, string> RaceName = new(StringComparer.Ordinal);
        public readonly HashSet<string> SeriesLen = new(StringComparer.Ordinal);

        public static IdMap Load()
        {
            using var stream = typeof(SpecIISave).Assembly.GetManifestResourceStream(MapResource)
                ?? throw new SaveException("The launcher's Spec II id map is missing.");
            using var reader = new StreamReader(stream, Encoding.UTF8);
            return Load(reader);
        }

        /// <summary>Lines may end in LF or CR LF.</summary>
        public static IdMap Load(TextReader reader)
        {
            var m = new IdMap();
            while (reader.ReadLine() is { } line)
            {
                if (line.Length == 0 || line[0] == '#') continue;
                var f = line.Split('\t');
                string from = f[1], to = f[2], name = f.Length > 3 ? f[3] : "-";
                switch (f[0])
                {
                    case "car": m.Car[N(from)] = N(to); m.SpecCar[N(to)] = N(from); break;
                    case "carname": m.CarName[N(from)] = Shown(name); break;
                    case "coursename": m.CourseName[N(from)] = Shown(name); break;
                    case "racetitle": m.RaceTitle[from] = name; break;
                    case "carneed": m.NeedsDisc.Add(N(from)); break;
                    case "enemy": m.Enemy[N(from)] = N(to); break;
                    case "diarycar": m.DiaryCar[N(from)] = N(to); break;
                    case "part": m.Part[L(from)] = L(to); break;
                    case "partdrop": m.PartDrop.Add(L(from)); break;
                    case "stock":
                        if (!m.Stock.TryGetValue(N(from), out var parts)) m.Stock[N(from)] = parts = [];
                        parts.Add(L(to));
                        break;
                    case "partneed": m.PartNeed[L(from)] = L(to); break;
                    case "wheelonly": m.WheelOnly.Add(N(from)); break;
                    case "wheelnone": m.WheelNone.Add(N(from)); break;
                    case "zonly": m.ZOnly.Add(L(from)); break;
                    case "rival": m.Rival.Add(N(from)); break;
                    case "race": m.Race[(int)N(from)] = (int)N(to); break;
                    case "racekey": m.RaceKey[N(from)] = N(to); m.RaceKeyLabel[N(from)] = name; break;
                    case "racename": m.RaceName[from] = to; break;
                    case "serieslen": m.SeriesLen.Add(from); break;
                    case "modrace": m.ModRace[(int)N(from)] = name; break;
                    case "racelost": m.RaceLost[(int)N(from)] = name; break;
                    case "course": m.Course[N(from)] = N(to); break;
                    case "colour": m.Colour[N(from)] = (int)N(to); break;
                    case "paint": m.PaintCount[N(from)] = (int)N(to); break;
                    case "prizediff": m.PrizeDiff.Add((int)N(from)); break;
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

        // (a name row holds the label, a space, then what a player sees)
        static string Shown(string name) => name[(name.IndexOf(' ') + 1)..];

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

        /// <summary>The car's name, "" where the map has none.</summary>
        public string Named(uint? specKey) => specKey is { } k ? CarName.GetValueOrDefault(k, "") : "";

        /// <summary>A car Z-tune has and GT4's disc hasn't: a hidden one, or one of Spec II's.</summary>
        public bool ZtuneCar(uint specKey) => Car.ContainsKey(specKey) || NeedsDisc.Contains(specKey);
    }

    // ---------------------------------------------------------------- the report

    const string Do = "do", Lost = "lost", Changed = "changed";

    // Every line there can be, in the order shown: what the player can do, what is lost, what is kept another way. Counted:
    // whether its count is of something they know. A code ending "-needs-disc" has nothing to say once the disc is set up.
    internal static readonly (string Code, string Kind, bool Counted, string Text)[] Lines =
    [
        ("driving-needs-disc", Do, false, "The car you're driving needs your Spec II disc: set it up in Z-tune before you play."),
        ("championship-needs-disc", Do, false, "Set up your Spec II disc in Z-tune before you play, or your championship in progress is cancelled."),
        ("car-needs-disc", Do, true, "Set up your Spec II disc in Z-tune to use these cars."),
        ("part-needs-disc", Do, true, "Set up your Spec II disc in Z-tune to keep these parts: without it, each car gets the nearest stage Z-tune has."),
        ("paint-needs-disc", Do, true, "Set up your Spec II disc in Z-tune to see these cars in their Spec II paint."),
        ("wheel-needs-disc", Do, true, "Set up your Spec II disc in Z-tune to see these cars on their Spec II wheels."),
        ("events-needs-disc", Do, true, "Set up your Spec II disc in Z-tune to see your results in Spec II's own events."),
        ("course-needs-disc", Do, true, "Set up your Spec II disc in Z-tune to see your Valencia lap times."),
        ("rivals-needs-disc", Do, false, "Set up your Spec II disc in Z-tune to race the same rivals in your championship."),
        ("film-needs-disc", Do, true, "Set up your Spec II disc in Z-tune before you develop the films of these cars."),
        ("film-paint-needs-disc", Do, true, "Set up your Spec II disc in Z-tune to see the Spec II paint in your films."),
        ("unknown-car", Do, true, "Some of your cars aren't Spec II v1.10's, and only v1.10 saves are known to convert whole."),
        ("licence-cheat", Do, true, "Turn the licence cheat on in Z-tune too, or the tests it passed for you will show as not passed."),
        ("championship-laps", Do, false, "Before you carry on your championship, set Z-tune's lap multiplier to match Spec II's."),
        ("lap-multiplier", Do, false, "If you want Spec II's lap multiplier, set it again in Z-tune's launcher."),
        ("card-not-read", Do, false, "To bring your photos and films too, choose the memory card's folder."),

        ("championship-cleared", Lost, false, "Your championship in progress has to be started again."),
        ("car-restocked", Lost, true, "These cars' parts couldn't be read, so they're back to the way you bought them."),
        ("part-removed", Lost, true, "Z-tune doesn't have these parts, so they were taken off."),
        ("race-numbers", Lost, true, "GT4 has no race numbers, so these cars lose theirs."),
        ("setting-dropped", Lost, true, "These cars used suspension or weight settings of Spec II's that GT4 doesn't have."),
        ("events-lost", Lost, true, "Z-tune can't show your results for these races and missions."),
        ("lap-record-dropped", Lost, true, "A course keeps only its ten best times, so some slower ones were left out."),
        ("course-dropped", Lost, true, "Z-tune's course list doesn't have Spec II's time trial courses."),
        ("favourite-course-dropped", Lost, true, "Z-tune's Arcade doesn't have these courses, so they're no longer favourites."),
        ("list-full", Lost, true, "The save had more cars or courses than GT4 can hold, so some were left off."),
        ("options-dropped", Lost, false, "GT4 doesn't have these Spec II options."),
        ("spec2-settings", Lost, false, "A GT4 save doesn't hold Spec II's own settings, so set them again in Z-tune's launcher where it has them."),
        ("deleted-car-stock", Lost, true, "Some cars you no longer have lost their old parts."),
        ("stays-behind", Lost, true, "Z-tune can't load Spec II's replays or ghosts, so they stay on the Spec II card."),
        ("online", Lost, false, "Your online account and online settings stay on the Spec II card."),
        ("film-course", Lost, true, "Films taken on Spec II's time trial courses stay on the Spec II card."),
        ("photo-damaged", Lost, true, "Some photos, films or slide shows are damaged and were left on the Spec II card."),
        ("other-saves", Lost, true, "Other Spec II saves stay on the card."),
        ("bad-id", Lost, false, "Some damaged entries in the save were cleared."),

        ("aspec", Changed, false, "Your A-spec points will show differently: Z-tune counts some different races."),
        ("completion", Changed, false, "Your game completion will show a different percentage: Z-tune counts some different races."),
        ("part-replaced", Changed, true, "Z-tune doesn't have these parts, so each car got its stock one instead."),
        ("wheel-removed", Changed, true, "Neither disc has a model of these cars' wheels, so they're on their stock ones."),
        ("lap-record-moved", Changed, true, "Your times on Spec II's time trial courses are now on the normal course."),
        ("favourite-course", Changed, true, "Favourite time trial courses are now the normal course."),
        ("diary", Changed, true, "Some days in your diary are shown a little differently from Spec II."),
        ("prizes", Changed, true, "For some of what you've won, GT4 gives a different prize car. You keep Spec II's, and GT4's isn't added."),
        ("used-cars", Changed, false, "Used cars you bought this week may be for sale again."),
        ("arcade-tuner", Changed, false, "The arcade tuner was switched off, because GT4 hides Gran Turismo Mode while one is on."),
        ("game-zone", Changed, false, "The game zone setting was put back to the US one."),
        ("language", Changed, false, "The language setting was put back to English."),
        ("counter-repaired", Changed, false, "The save and its garage file didn't quite match, which Spec II allows, so they were matched up."),
        ("garage-key", Changed, false, "A damaged entry in the garage file was put right."),
        ("photo-exists", Changed, true, "The Z-tune card already had some of these photos or films, so they were left as they are."),
        ("slide-exists", Changed, false, "The Z-tune card has its own slide show list, so Spec II's wasn't copied."),
        ("card-has-file", Changed, true, "The card already had some of these, so they were left as they are."),
        ("no-icon", Changed, false, "The save had no icon, so the new one has none."),
    ];

    internal sealed class ReportList
    {
        sealed class Line
        {
            public readonly HashSet<string> Keys = [];                              // things counted once each
            public readonly SortedSet<string> Items = new(StringComparer.Ordinal);  // their names
            public int More;                                                        // things with no key of their own
            public string? Text;
        }

        readonly Dictionary<string, Line> _lines = [];

        /// <summary>item: a name for the list. key: what is counted, once however often it is added; without one, n.</summary>
        public void Add(string code, string? item = null, string? key = null, int n = 1, string? text = null)
        {
            if (!_lines.TryGetValue(code, out var line)) _lines[code] = line = new Line();
            if (!string.IsNullOrEmpty(item)) line.Items.Add(item);
            if (key != null) line.Keys.Add(key);
            else line.More += n;
            line.Text = text ?? line.Text;
        }

        /// <summary>A line made by another list (the photos').</summary>
        public void Add(Note n)
        {
            Add(n.Code, n: n.Count);
            foreach (var item in n.Items) _lines[n.Code].Items.Add(item);
        }

        public List<Note> Notes(bool image = false)
        {
            var notes = Lines.Where(l => _lines.ContainsKey(l.Code) && !(image && l.Code.EndsWith("-needs-disc", StringComparison.Ordinal)))
                .Select(l =>
                {
                    var line = _lines[l.Code];
                    return new Note(l.Code, l.Kind, line.Text ?? l.Text, l.Counted ? line.Keys.Count + line.More : 0, [.. line.Items]);
                }).ToList();
            if (notes.Count(n => _lines.ContainsKey(n.Code)) != _lines.Keys.Count(c => !(image && c.EndsWith("-needs-disc", StringComparison.Ordinal))))
                throw new InvalidOperationException("a report line that isn't in the table");
            return notes;
        }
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
        public bool UsesZtune;    // the save holds something only Z-tune has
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
            Report.Add("bad-id");
            return None;
        }

        // names, records, money won, B-spec experience (func_0043B168 copies the block raw); the beta's has three fields more,
        // among them the online account and its password, which are left where they are
        void Common()
        {
            _in.AsSpan(0x10, 0x80).CopyTo(Out.AsSpan(0x10));
            Out[0x90] = Math.Min(_in[0x94], (byte)2);             // met_type
            _in.AsSpan(0xE8, 0x180).CopyTo(Out.AsSpan(0xA4));     // B-spec experience
            // (also the entrance server's port and the like; its address field holds Spec II's settings string instead)
            if (_in.AsSpan(0x95, 0x40).ContainsAnyExcept((byte)0) || _in.AsSpan(0x39B94, 0x44).ContainsAnyExcept((byte)0)
                || _in[0x39B54] != 0 && !Regex.IsMatch(Text(_in.AsSpan(0x39B54, 0x40)), SettingsForm, RegexOptions.CultureInvariant))
                Report.Add("online");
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
                var day = $"{i}";
                if (table >= TableCount)
                {
                    id = (ulong)RaceTable << 32 | NoRace; // (func_00443E90 doesn't check the table number)
                    Report.Add("bad-id");
                }
                else if (table is CarTable or EnemyTable)
                {
                    if (type is 1 or 2) // got or sold a car: the diary names it from the car's own row; the paint is at +1
                    {
                        if (table == EnemyTable && (map.Enemy.TryGetValue(key, out var car) || map.DiaryCar.TryGetValue(key, out car)))
                        {
                            Out[e + 1] = (byte)Paint(map.SpecCar.GetValueOrDefault(car, car), Out[e + 1]).Paint;
                            id = car;
                        }
                        else
                        {
                            if (map.SpecKey(id) is { } spec) Out[e + 1] = (byte)Paint(spec, Out[e + 1]).Paint;
                            id = map.CarId(id);
                        }
                    }
                    else id = map.CarId(id);
                }
                else if (table == RaceTable && map.RaceKey.TryGetValue(key, out var race))
                {
                    id = (ulong)RaceTable << 32 | race;
                    if (race == NoRace) Report.Add("diary", map.RaceTitle.GetValueOrDefault(map.RaceKeyLabel.GetValueOrDefault(key, "")), day);
                }
                else if (table == CourseTable && map.Course.TryGetValue(key, out var course))
                {
                    id = (ulong)CourseTable << 32 | course;
                    Report.Add("diary", map.CourseName.GetValueOrDefault(course), day);
                }
                else if (table == WheelTable && !options.SpecIIImage && (map.WheelOnly.Contains(key) || map.WheelNone.Contains(key)))
                    Report.Add("diary", key: day);
                Put64(Out, e + 8, id);
            }
        }

        // the paint number byte (variation order) of a car, by its Spec II key: the two Altezzas have each other's model in
        // Z-tune, so the same paint has another number. Extra: a paint only Spec II's disc has
        (int Paint, bool Extra) Paint(uint car, int paint)
        {
            if (paint is < 0 or > 0x7F) return (paint, false);
            // (the rows are keyed by key << 8: a damaged id's key past 24 bits is no car of theirs)
            if (car < 1 << 24 && map.Colour.TryGetValue(car << 8 | (uint)paint, out var mine)) paint = mine;
            return (paint, map.PaintCount.TryGetValue(car, out var count) && paint >= count);
        }

        // 1000 records of 32 bytes, the tail, the car being driven (func_00435A90); the other developed cars are in `garage`
        void GarageSection()
        {
            var riding = (int)U32(_in, 0x13620);
            if (riding is < -1 or >= 1000)
            {
                riding = -1;
                Report.Add("bad-id");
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
            var (current, _) = Car(_in.AsSpan(0x1363C, BetaCar), count: riding >= 0, $"car{riding}");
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
                Report.Add("counter-repaired");
            }
            if (U32(index, 0x38) != src.Key) Report.Add("garage-key");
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
            var spec = map.SpecKey(id);
            var mine = $"car{i}";
            if (spec is { } car)
            {
                var (paint, extra) = Paint(car, (int)(flags >> 2 & 0x7F));
                flags = flags & ~(0x7FUL << 2) | (ulong)paint << 2;
                if (occupied)
                {
                    if (!map.SpecCars.Contains(car)) Report.Add("unknown-car", key: mine);
                    if (map.NeedsDisc.Contains(car))
                    {
                        Report.Add("car-needs-disc", map.Named(car), mine);
                        if (i == riding) Report.Add("driving-needs-disc", map.Named(car), mine);
                    }
                    if (extra) Report.Add("paint-needs-disc", map.Named(car), mine);
                    UsesZtune |= map.ZtuneCar(car) || extra;
                }
            }
            flags &= (1UL << 45) - 1; // bits 45 up are Z-tune's driving aids mark
            if (occupied && (more >> 10 & 0x7F) != 127) Report.Add("race-numbers", map.Named(spec), mine);
            more &= 0xFFFFFFFF000003FF; // bits 0..9: how lately driven; 10..16 are the beta's race number
            Put64(Out, to, map.CarId(id));
            Put64(Out, to + 0x10, U64(_in, from + 0x10));

            if ((flags & 2) != 0)
            {
                var (plain, _, check) = DecryptSlot(src.Garage.AsSpan(0x40 + BetaSlot * i, BetaSlot).ToArray(), src.Key, i, beta: true);
                if (Crc32(plain.AsSpan(0, BetaCar)) == check)
                {
                    // (the driven car's slot is old or filler: its car is the one in GAMEDATA)
                    var (converted, oil) = Car(plain.AsSpan(0, BetaCar), count: i != riding, mine);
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
                    Report.Add(occupied ? "car-restocked" : "deleted-car-stock", map.Named(spec), mine);
                }
            }
            Put64(Out, to + 8, flags);
            Put64(Out, to + 0x18, more);
        }

        // A packed car: three settings sheets (0x190 bytes in the beta, 0x178 in GT4), then wheels, sheet in use, parts owned
        // and wear, the same in both. Returns the car, and how much of its oil is used (0..100). count: a car the player has,
        // whose notes are reported under `mine`
        (byte[] Car, uint Oil) Car(ReadOnlySpan<byte> from, bool count, string mine)
        {
            var car = new byte[CarData];
            var notes = new List<(string Code, string? Slot)>();
            var zonly = false;
            void Say(string code, string? slot = null) => notes.Add((code, slot));
            ulong Checked(ulong id)
            {
                if (!Senseless(id)) return id;
                Say("bad-id");
                return None;
            }
            var first = map.SpecKey(U64(from, 0));
            for (var k = 0; k < 3; k++)
            {
                int b = k * 0x190, a = k * 0x178;
                from.Slice(b, 0x169).CopyTo(car.AsSpan(a));
                if (from.Slice(b + 0x16A, 5).ContainsAnyExcept((byte)0)) Say("setting-dropped");
                ulong id = Checked(U64(car, a)), made = Checked(U64(car, a + 8)), variation = Checked(U64(car, a + 0x10));
                var key = map.SpecKey(id);
                // +8: the opponent row a prize car was made from (func_00444690), none for a plain car (func_00444480)
                if (made != None && (uint)(made >> 32) == EnemyTable && map.Enemy.ContainsKey((uint)made)) made = None;
                Put64(car, a, map.CarId(id));
                Put64(car, a + 8, map.CarId(made));
                Put64(car, a + 0x10, variation);
                if (key is { } spec)
                {
                    // the variation (the car's paint set) of a car Z-tune keeps under a new key is that key
                    if (map.Car.TryGetValue(spec, out var moved) && variation != None)
                        Put64(car, a + 0x10, (ulong)VariationTable << 32 | moved);
                    car[a + 0x18] = (byte)Paint(spec, (sbyte)car[a + 0x18]).Paint; // (reported from the car's record)
                }
                for (var at = 0x20; at <= 0x108; at += 8) Put64(car, a + at, Fitted(U64(car, a + at), key));
            }
            from.Slice(0x4B0, 0x50).CopyTo(car.AsSpan(0x468));
            for (var at = 0x468; at < 0x488; at += 8) Put64(car, at, Fitted(U64(car, at), first)); // wheels, by tyre kind
            var sheet = (int)U32(car, 0x488); // the sheet in use (func_00441248 doesn't check it)
            if (sheet is < 0 or > 2)
            {
                Say("bad-id");
                Put32(car, 0x488, (uint)Math.Clamp(sheet, 0, 2));
            }
            if (count)
            {
                var name = map.Named(first);
                UsesZtune |= zonly;
                foreach (var (code, slot) in notes)
                    Report.Add(code, slot == null ? name : name.Length == 0 ? slot : $"{name}: {slot}", code == "bad-id" ? null : mine);
            }
            return (car, OilUsed(car.AsSpan(0x498, 0x20)));

            ulong Fitted(ulong id, uint? of)
            {
                var fitted = PartId(id, of, Say);
                if (fitted == None) return fitted;
                zonly |= (uint)(fitted >> 32) == WheelTable ? map.WheelOnly.Contains((uint)fitted) : map.ZOnly.Contains(fitted);
                return fitted;
            }
        }

        // the slots a part id's table names, for the report
        static readonly string[] Slots = ["car", "brakes", "brake controller", "suspension", "stability control", "traction control",
            "body reinforcement", "racing modification", "weight reduction", "steering", "drivetrain", "gearbox", "engine", "engine tune",
            "turbo kit", "port polishing", "engine balancing", "displacement increase", "computer chip", "intercooler", "exhaust",
            "clutch", "flywheel", "propeller shaft", "limited slip differential", "front tires", "rear tires", "nitrous",
            "supercharger", "wheels", "wing", "tire size", "tire compound", "tire grip"];

        ulong PartId(ulong id, uint? car, Action<string, string?> say)
        {
            if (id == None) return id;
            uint table = (uint)(id >> 32), key = (uint)id;
            if (table >= TableCount)
            {
                say("bad-id", null);
                return None;
            }
            var slot = table < Slots.Length ? Slots[table] : "part";
            if (table == WheelTable && map.WheelNone.Contains(key))
            {
                say("wheel-removed", null);
                return None;
            }
            if (table == WheelTable && map.WheelOnly.Contains(key))
            {
                say("wheel-needs-disc", null);
                return id;
            }
            if (map.Part.TryGetValue(id, out var mine))
            {
                // no row without the disc, and then the game would build the car from another part's numbers
                if (options.SpecIIImage || !map.PartNeed.TryGetValue(mine, out var near)) return mine;
                say("part-needs-disc", slot);
                return near;
            }
            if (!map.PartDrop.Contains(id)) return id;
            if (car is { } c && map.Stock.TryGetValue(c, out var stock))
                foreach (var part in stock)
                    if (part >> 32 == table)
                    {
                        say("part-replaced", slot);
                        return part;
                    }
            say("part-removed", slot);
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
                if ((word & 15) == 1 && (word >> 4 & 15) == 12 && word >> 28 == 0xA) Report.Add("licence-cheat");
                if (map.Race.TryGetValue(i, out var mine)) Put32(Out, 0x13AC0 + 4 * mine, word);
                else if (word == NoResult) continue;
                else if (map.ModRace.TryGetValue(i, out var code))
                {
                    ModEvents[code] = word;
                    // the race's label inside Z-tune's code: am_zzs2fourcylx_0001 is am_fourcyl_0001
                    var label = code[..3] + code[7..^6] + code[^5..];
                    Report.Add("events-needs-disc", map.RaceTitle.GetValueOrDefault(label), $"{i}");
                }
                else if (map.RaceLost.TryGetValue(i, out var lost))
                {
                    ModEvents[lost] = word;
                    // (a row with no title is a test row of the disc's: nothing to tell)
                    if (map.RaceTitle.GetValueOrDefault(lost) is { } title) Report.Add("events-lost", title, title);
                }
                // (else a row that holds no race: nothing a player has)
            }
            UsesZtune |= ModEvents.Count > 0;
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
                    if (id == ((ulong)CourseTable << 32 | ValenciaCourse))
                        for (var k = 0; k < Times(r).Count; k++)
                        {
                            Report.Add("course-needs-disc", map.CourseName.GetValueOrDefault(ValenciaCourse));
                            UsesZtune = true;
                        }
                }
            }
            // Spec II's time trial courses that GT4 hasn't: their records go to the course itself, among its own
            foreach (var r in moved)
            {
                // the nine bytes from 0x228: the B-spec driver's knowledge of the course, the best A-spec points
                var times = Times(r);
                if (times.Count == 0 && !r.AsSpan(0x228, 9).ContainsAnyExcept((byte)0)) continue;
                var course = map.Course[(uint)U64(r, 0)];
                var id = (ulong)CourseTable << 32 | course;
                var name = map.CourseName.GetValueOrDefault(course);
                foreach (var _ in times) Report.Add("lap-record-moved", name);
                if (!rows.TryGetValue(id, out var there))
                {
                    Put64(r, 0, id);
                    rows[id] = [r];
                    continue;
                }
                var into = there[0];
                for (var b = 0x228; b <= 0x230; b++) into[b] = Math.Max(into[b], r[b]);
                if (times.Count == 0) continue;
                // as the game puts a time in (func_00433178, func_00433028): after those as fast, the eleventh falls off
                var all = Times(into).Concat(times).OrderBy(e => U32(e, 0)).ToList();
                var none = EmptyRecord().AsSpan(8, 0x30).ToArray();
                for (var k = 0; k < 10; k++) (k < all.Count ? all[k] : none).CopyTo(into, 8 + 0x30 * k);
                for (var k = 10; k < all.Count; k++) Report.Add("lap-record-dropped", name);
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
                    var time = (i < 128 ? 0x146C0 + row * i : 0x262C0 + row * (i - 128)) + 8 + 0x30 * k;
                    var id = Good(U64(Out, time + 8));
                    if (i < 128 && U32(Out, time) != NoTime && map.SpecKey(id) is { } car) UsesZtune |= map.ZtuneCar(car);
                    Put64(Out, time + 8, RecordCar(id));
                }
        }

        // the rankings name no car for an opponent's row, the disc's own too: it becomes the car it is
        ulong RecordCar(ulong id) =>
            (uint)(id >> 32) == EnemyTable && map.DiaryCar.TryGetValue((uint)id, out var car) ? car : map.CarId(id);

        // a row's times that are set, 0x30 bytes each, best first
        static List<byte[]> Times(byte[] record) => Enumerable.Range(0, 10).Where(k => U32(record, 8 + 0x30 * k) != NoTime)
            .Select(k => record.AsSpan(8 + 0x30 * k, 0x30).ToArray()).ToList();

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
            for (var i = 119; i < 125; i++) // missions 35 to 40, which GT4 hasn't
                for (var k = 0; k < 10; k++)
                    if (U32(_in, 0x26C20 + 0x1F8 * i + 0x2C * k) != NoTime)
                    {
                        var mission = $"usl0m00{i - 84}";
                        var title = map.RaceTitle.GetValueOrDefault(mission);
                        Report.Add("events-lost", title, title ?? mission);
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
                if (id != None) cars.Add(map.CarId(id));
            }
            var courses = new SortedSet<ulong>();
            for (var i = 0; i < 128; i++)
            {
                var id = Good(U64(_in, 0x38240 + 8 * i));
                if (id == None) continue;
                // (table 0: a course id an older build cut to its key, which GT4 still finds by func_0042EAE8's retry)
                if ((uint)(id >> 32) is 0 or CourseTable && map.Course.ContainsKey((uint)id))
                    Report.Add("course-dropped", map.CourseName.GetValueOrDefault((uint)id), $"{(uint)id}");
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
            if (ids.Count > size) Report.Add("list-full", n: ids.Count - size);
        }

        // capacity, count, 32 ids (func_004303F8)
        void Favourites(int from, int to, bool courses)
        {
            var count = Math.Clamp((int)U32(_in, from + 4), 0, 32);
            var ids = new List<ulong>();
            for (var i = 0; i < count; i++)
            {
                var id = Good(U64(_in, from + 8 + 8 * i));
                if (!courses) id = map.CarId(id);
                else if (id != None && map.Course.TryGetValue((uint)id, out var course))
                {
                    id = (ulong)CourseTable << 32 | course;
                    Report.Add("favourite-course", map.CourseName.GetValueOrDefault(course), $"{course}");
                }
                if (courses && id != None && ((uint)(id >> 32) is not (0 or CourseTable) || !map.ArcCourse.Contains((uint)id)))
                {
                    Report.Add("favourite-course-dropped", map.CourseName.GetValueOrDefault((uint)id), $"{(uint)id}");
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
                // (a bit with no home: a prize GT4 doesn't give. A car won with it is in the garage)
                if (map.Present.TryGetValue(bit, out var mine)) Set(mine);
                if (map.PrizeDiff.Contains(bit)) Report.Add("prizes");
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
            var title = map.RaceTitle.GetValueOrDefault(label);
            if ((label.Length != 0 || live)
                && (!map.RaceName.TryGetValue(label, out mine!) || map.SeriesLen.Contains(label) || mine.Length >= 0x20))
            {
                var why = map.RaceName.ContainsKey(label) ? "it has a different number of races in Z-tune" : "Z-tune doesn't have it";
                if (live)
                    Report.Add("championship-cleared", title, text: title == null ? $"Your championship in progress has to be started again, because {why}."
                        : $"Your {title} championship in progress has to be started again, because {why}.");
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
                if (map.SpecKey(id) is { } car)
                {
                    Put32(Out, at + 8, (uint)Paint(car, (int)U32(Out, at + 8)).Paint);
                    UsesZtune |= live && map.ZtuneCar(car);
                }
                // Spec II's own tuned rival: Z-tune copies its row from the disc under the same key (func_00444690)
                var rival = k > 0 && id != None && (uint)(id >> 32) == EnemyTable && map.Rival.Contains((uint)id);
                rivals |= rival;
                Put64(Out, at, rival ? id : map.CarId(id));
            }
            // Spec II's own series (Z-tune's label for it) is there only with the disc: without it the game drops the championship
            if (live && mine.Contains("zzs2", StringComparison.Ordinal))
            {
                Report.Add("championship-needs-disc", title);
                UsesZtune = true;
            }
            if (rivals && live)
            {
                Report.Add("rivals-needs-disc", title);
                UsesZtune = true;
            }
            if (live && U32(_in, 0x39D54) > 1) Report.Add("championship-laps", title);
        }

        // used cars bought this week, by their place in the disc's own lot lists, which differ (func_0043B690)
        void UsedCars()
        {
            Put32(Out, 0x38920, U32(_in, 0x389A0)); // the week
            if (_in.AsSpan(0x38980, 0x20).ContainsAnyExcept((byte)0))
                Report.Add("used-cars");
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
                Report.Add("arcade-tuner");
            }
            if (U32(Out, r + 0x11C0) != 2) // game zone: US, the disc's only car list and scripts
            {
                Put32(Out, r + 0x11C0, 2);
                Report.Add("game-zone");
            }
            if (U32(Out, r + 4) != 1) // language: the only one the US disc has texts for
            {
                Put32(Out, r + 4, 1);
                Report.Add("language");
            }
            if (_noFavourites) Put32(Out, r + 0x10E4, 0); // limit_favorite_course_only with no course left
            Resume &= U32(_in, 0x3A060) <= 0x100; // (a stack was saved)
            if (Resume) // project, page and menu stack: resuming the championship needs them (loadMenuStack)
                _in.AsSpan(0x3A020, 0x144).CopyTo(Out.AsSpan(r + 0x1600));
            else Put32(Out, r + 0x1600 + 0x40, uint.MaxValue);       // menus: no saved position (func_0042FB48)

            // what only the beta has: professional controls, strict penalties, the licence test's racing line
            if (U32(_in, b + 0x10D4) != 0 || U32(_in, b + 0x10D8) != 0) Report.Add("options-dropped", "Professional controls");
            if (U32(_in, b + 0x10F4) != 0) Report.Add("options-dropped", "Strict penalties");
            if (U32(_in, b + 0x10F8) != 1) Report.Add("options-dropped", "Licence test racing line setting");
            if (U32(_in, 0x39D54) > 1 && Out[0x38890] == 0) Report.Add("lap-multiplier"); // (else the championship's own line)
            Spec2Settings();
        }

        // Spec II's own settings, a string where the beta keeps the online entrance address: only its known form is read
        void Spec2Settings()
        {
            var m = Regex.Match(Text(_in.AsSpan(0x39B54, 0x40)), SettingsForm, RegexOptions.CultureInvariant);
            if (!m.Success) return;
            var v = m.Groups.Values.Skip(1).Select(g => int.Parse(g.Value, CultureInfo.InvariantCulture)).ToArray();
            void Say(string setting) => Report.Add("spec2-settings", setting);
            if (v[0] > 0 && (v[0] & 1) != 0) Say("Random prize cars");
            if (v[0] > 0 && (v[0] & 2) != 0) Say("Random tracks");
            if (v[1] != -1 || v[2] != -1 || v[3] != -1) Say("Stability and traction overrides");
            if (v[5] != 1) Say("Owned car marks");
            if (v[6] != 1) Say("Video mode");
            if (v[7] != 8) Say("Race cameras");
            if (v[8] != -1) Say("Gauge");
            if (v[9] != 2) Say("Transmission volume");
        }
    }

    const string SettingsForm = @"\Ar=(-?\d{1,4});o=(-?\d{1,4});u=(-?\d{1,4});t=(-?\d{1,4});as=(-?\d{1,4});so=(-?\d{1,4});vm=(-?\d{1,4});c=(-?\d{1,4});g=(-?\d{1,4});tm=(-?\d{1,4})\z";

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

    static Summary Summarize(Source src, IdMap map, Job job, Options options)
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
        // the wins the Status page shows: first places among the finishing-position counts at 0x5C (func_0043AFF0)
        var won = Math.Max(0, (int)U32(p, 0x60));
        // the points as each game's GT Mode totals them; with the disc, Z-tune adds Spec II's own events and its
        // missions 35 to 40, whose words are in modevents.ini
        var points = map.Count2.Sum(i => Score(Word(i)));
        var countZ = map.CountZ.ToHashSet();
        var mine = map.Race.Where(r => countZ.Contains(r.Value)).Sum(r => Score(Word(r.Key)));
        if (options.SpecIIImage)
            mine += map.ModRace.Keys.Concat(map.RaceLost.Where(r => r.Value.StartsWith("usl0m", StringComparison.Ordinal)).Select(r => r.Key))
                .Sum(i => Score(Word(i)));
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
        return new Summary(key, map.Named(key), money, cars, days, licences, won, laps, points, mine, job.UsesZtune);
    }

    // ---------------------------------------------------------------- the output

    // the save folder's files and modevents.ini, by their paths under the card
    static List<(string Path, byte[] Bytes)> SaveFiles(Source src, Job job)
    {
        var files = new List<(string Name, byte[] Bytes)> { (Saves.Gt4Save, EncryptData(job.Out, src.Nonce)), ("garage", job.Garage), ("icon.sys", IconSys(src.IconSys)) };
        if (src.Icon != null) files.Add(("icon0.ico", src.Icon));
        else job.Report.Add("no-icon");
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
            else report.Add("card-has-file", key: top);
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
    const int Tries = 4096; // for some keys no block does (the bits that must agree can't): then Z-tune's own rule alone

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

    /// <summary>Z-tune's index block that every build reads: the stamp counts up from the save's until it does. Where none
    /// does, the save's stamp, and Z-tune's reading alone.</summary>
    internal static byte[] EncryptIndexForAll(byte[] plain, uint key)
    {
        var lcg = new Lcg(key, beta: false);
        uint r0 = lcg.Next(), r1 = lcg.Next();
        var pairs = MustAgree(r1, 0x40 * 8);
        var first = U32(plain, 0x3C) == 0 ? 1 : U32(plain, 0x3C);
        byte[]? d = null;
        for (var i = 0u; i < Tries && d == null; i++)
        {
            var stamp = first + i;
            var body = IndexBody(plain, key, stamp, r0);
            if (stamp != 0 && Agree(body, pairs)) d = body;
        }
        d ??= IndexBody(plain, key, first, r0);
        Shuffle(d, r1, undo: false);
        return d;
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

    /// <summary>Z-tune's slot that every build reads: the seed counts up from the one given until it does. Where none
    /// does, the seed given, and Z-tune's reading alone.</summary>
    internal static byte[] EncryptSlotForAll(byte[] plain, uint key, int index, uint seed, int carSize)
    {
        var check = Crc32(plain.AsSpan(0, carSize));
        var pairs = MustAgree(key + (uint)index, (plain.Length + 8) * 8);
        byte[]? d = null;
        for (var i = 0u; i < Tries && d == null; i++)
        {
            var body = SlotBody(plain, key, seed + i, check, beta: false);
            if (Agree(body, pairs)) d = body;
        }
        d ??= SlotBody(plain, key, seed, check, beta: false);
        Shuffle(d, key + (uint)index, undo: false);
        return d;
    }
}
