// The Spec II save converter (SpecIISave.cs) on a save made here, and a console for a real one:
//   dotnet run --project tests/launcher/settings.csproj --artifacts-path <its own> --property:StartupObject=SpecIISaveTests -- test
//     ... -- convert <Spec II save or card folder> <new card folder> [--no-specii-paints] [--overwrite]
//     ... -- read <Spec II save or card folder>
//     ... -- roundtrip <Spec II save folder>     (its ciphers undone and done again, byte for byte)
using System.Buffers.Binary;
using GT4Launcher;

static class SpecIISaveTests
{
    static int _bad;

    static void Same<T>(T want, T got, string what)
    {
        if (EqualityComparer<T>.Default.Equals(want, got)) return;
        _bad++;
        Console.WriteLine($"{what}: want {want}, got {got}");
    }

    static int Main(string[] args)
    {
        try
        {
            switch (args.Length > 0 ? args[0] : "test")
            {
                case "convert" when args.Length >= 3:
                    var result = SpecIISave.Convert(args[1], args[2], new SpecIISave.Options
                    {
                        KeepSpecIIPaints = !args.Contains("--no-specii-paints"),
                        Overwrite = args.Contains("--overwrite"),
                    });
                    Console.WriteLine(result.SaveDir);
                    if (result.ModEvents != null) Console.WriteLine(result.ModEvents);
                    Print(result.Summary);
                    foreach (var n in result.Report) Console.WriteLine($"  [{n.Code} x{n.Count}] {n.Text}");
                    return 0;
                case "read" when args.Length >= 2:
                    Print(SpecIISave.Read(args[1]));
                    return 0;
                case "roundtrip" when args.Length >= 2:
                    Roundtrip(args[1]);
                    break;
                case "test":
                    var dir = Path.Combine(Path.GetTempPath(), "specii-save-test-" + Guid.NewGuid().ToString("N"));
                    try
                    {
                        Shuffles();
                        Test(dir);
                        _bad += SpecIIPhotosTests.Test(Path.Combine(dir, "photos"));
                    }
                    finally { Directory.Delete(dir, true); }
                    break;
                default:
                    Console.WriteLine("test | convert <save> <card> [--no-specii-paints] [--overwrite] | read <save> | roundtrip <save>");
                    return 2;
            }
        }
        catch (SpecIISave.SaveException e)
        {
            Console.WriteLine(e.Message);
            if (e.InnerException != null) Console.WriteLine(e.InnerException);
            return 1;
        }
        Console.WriteLine(_bad == 0 ? "Spec II save: all right" : $"Spec II save: {_bad} wrong");
        return _bad == 0 ? 0 : 1;
    }

    static void Print(SpecIISave.Summary s) =>
        Console.WriteLine($"car {s.CarKey} {s.Car}, {s.Credits} Cr., {s.Cars} cars, {s.Days} days, {s.LicencesPassed} licence tests, "
            + $"{s.RacesWon} races won, {s.LapRecords} lap records, A-spec {s.ASpecPoints} (Z-tune {s.ASpecPointsZTune})");

    static uint U32(byte[] b, int at) => BinaryPrimitives.ReadUInt32LittleEndian(b.AsSpan(at));
    static ulong U64(byte[] b, int at) => BinaryPrimitives.ReadUInt64LittleEndian(b.AsSpan(at));
    static void Put32(byte[] b, int at, uint v) => BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(at), v);
    static void Put64(byte[] b, int at, ulong v) => BinaryPrimitives.WriteUInt64LittleEndian(b.AsSpan(at), v);

    static void Roundtrip(string dir)
    {
        var src = SpecIISave.Source.Load(dir);
        dir = File.Exists(Path.Combine(dir, Saves.SpecIISave)) ? dir : Path.Combine(dir, Saves.SpecIISave);
        var data = File.ReadAllBytes(Path.Combine(dir, Saves.SpecIISave));
        Same(true, SpecIISave.EncryptData(src.Payload, src.Nonce, beta: true).SequenceEqual(data), "the game data file again");
        Same(true, SpecIISave.EncryptIndex(src.Index, src.Key, beta: true).SequenceEqual(src.Garage.Take(0x40)), "the index block again");
        var good = 0;
        for (var i = 0; i < 1000; i++)
        {
            var slot = src.Garage.AsSpan(0x40 + i * SpecIISave.BetaSlot, SpecIISave.BetaSlot).ToArray();
            var (plain, seed, check) = SpecIISave.DecryptSlot(slot, src.Key, i, beta: true);
            if (SpecIISave.Crc32(plain.AsSpan(0, SpecIISave.BetaCar)) != check) continue;
            good++;
            Same(true, SpecIISave.EncryptSlot(plain, src.Key, i, seed, SpecIISave.BetaCar, beta: true).SequenceEqual(slot), $"slot {i} again");
        }
        Console.WriteLine($"{good} written slots");
    }

    const uint Key = 0x1234ABCD, Nonce = 0x0BADF00D;
    const ulong None = ulong.MaxValue;

    static ulong Id(uint table, uint key) => (ulong)table << 32 | key;

    // a packed car of the beta's: three sheets of 0x190 and the tail
    static byte[] Car(uint key, byte colour, float oil, ulong engine, ulong wheel)
    {
        var car = new byte[SpecIISave.BetaCar];
        for (var k = 0; k < 3; k++)
        {
            var b = k * 0x190;
            for (var at = 0; at <= 0x108; at += 8) Put64(car, b + at, None);
            Put64(car, b, Id(0, key));
            Put64(car, b + 0x10, Id(42, 777));
            car[b + 0x18] = colour;
            Put64(car, b + 0x38, engine);
            car[b + 0x169] = 0xFF;
        }
        for (var at = 0x4B0; at < 0x4D0; at += 8) Put64(car, at, None);
        Put64(car, 0x4B0, wheel);
        BinaryPrimitives.WriteSingleLittleEndian(car.AsSpan(0x4E0 + 8), oil);
        return car;
    }

    static void Record(byte[] p, int i, ulong id, uint flags)
    {
        var at = 0xB920 + 0x20 * i;
        Put64(p, at, id);
        Put64(p, at + 8, flags);
        Put64(p, at + 0x18, 0x0001FC00); // driven last, no race number
    }

    // a course record row with one time, or none
    static void Course(byte[] p, int row, uint course, uint time, ulong car)
    {
        var at = 0x14740 + 0x238 * row;
        Put64(p, at, Id(34, course));
        for (var k = 0; k < 10; k++)
        {
            Put32(p, at + 8 + 0x30 * k, 0x157529FF);
            Put64(p, at + 8 + 0x30 * k + 8, None);
        }
        if (time == 0) return;
        Put32(p, at + 8, time);
        Put64(p, at + 16, car);
    }

    // the draws, and the blocks written for Z-tune
    static void Shuffles()
    {
        SpecIISave.Draw[] rules = [SpecIISave.Draw.Ztune, SpecIISave.Draw.Ps2, SpecIISave.Draw.Pcsx2];
        // a word that rounds up to 2^32; a product the EE's multiplier takes below the integer it sits on
        Same("3 2 2", string.Join(' ', rules.Select(r => SpecIISave.Target(uint.MaxValue, 3, r))), "draw rounding");
        Same("256 256 257", string.Join(' ', rules.Select(r => SpecIISave.Target(0x80000000, 514, r))), "draw multiply");

        // (slots whose draws differ between the rules: the seed has to be found)
        for (var i = 0; i < 8; i++)
        {
            var key = Key + (uint)i;
            var body = Enumerable.Range(0, SpecIISave.RetailSlot - 8).Select(n => (byte)(n * 7 + i)).ToArray();
            var slot = SpecIISave.EncryptSlotForAll(body, key, i, 99, SpecIISave.RetailCar);
            Same(1, rules.Select(r => Undone(slot, key + (uint)i, r)).Distinct().Count(), "slot for every rule");
            Same(true, SpecIISave.DecryptSlot(slot, key, i, beta: false).Plain.SequenceEqual(body), "and read back");

            var block = body[..0x40];
            Put32(block, 0x38, key);
            Put32(block, 0x3C, 6);
            var head = SpecIISave.EncryptIndexForAll(block, key);
            var seed = IndexSeed(key);
            Same(1, rules.Select(r => Undone(head, seed, r)).Distinct().Count(), "index for every rule");
            Same(true, SpecIISave.DecryptIndex(head, key, beta: false).AsSpan(0, 0x3C).SequenceEqual(block.AsSpan(0, 0x3C)), "and read back");
        }

        static string Undone(byte[] block, uint seed, SpecIISave.Draw rule)
        {
            var d = (byte[])block.Clone();
            SpecIISave.Shuffle(d, seed, undo: true, rule);
            return System.Convert.ToHexString(d);
        }

        // the second word of GT4's second generator from the key (func_001CB900)
        static uint IndexSeed(uint key)
        {
            var v = (key * 17 + 17) * 17 + 17;
            return v ^ System.Numerics.BitOperations.RotateLeft(v, 16);
        }
    }

    // a Spec II course list: capacity, count, 32 ids
    static void Favourite(byte[] p, int at, params ulong[] ids)
    {
        Put32(p, at, 30);
        Put32(p, at + 4, (uint)ids.Length);
        for (var i = 0; i < 32; i++) Put64(p, at + 8 + 8 * i, i < ids.Length ? ids[i] : None);
    }

    // one conversion of a save folder, with its GT4 payload
    static (byte[] Payload, SpecIISave.Result Result) Converted(string save, byte[] p, string card)
    {
        Seal(p);
        File.WriteAllBytes(Path.Combine(save, Saves.SpecIISave), SpecIISave.EncryptData(p, Nonce, beta: true));
        var result = SpecIISave.Convert(save, card);
        return (SpecIISave.DecryptData(File.ReadAllBytes(Path.Combine(result.SaveDir, Saves.Gt4Save)), beta: false)!.Value.Payload, result);
    }

    static void Test(string dir)
    {
        var map = SpecIISave.IdMap.Load();
        const uint altezza = 429; // Spec II's RS200: another key and other paint numbers in Z-tune
        var mine = map.Car[altezza];
        var moved = map.Race.First(r => r.Key != r.Value);
        var modRace = map.ModRace.First();
        var lost = map.RaceLost.First().Key;
        var mission = map.RaceLost.First(x => x.Value == "usl0m0035").Key;
        var counted = map.Count2.First(i => map.Race.TryGetValue(i, out var to) && map.CountZ.Contains(to));
        var drop = map.PartDrop.First(d => d.Value == "en_mustang_gt_05_b").Key;
        var wheel = map.WheelOnly.Min();
        var noModel = map.WheelNone.Keys.Min();
        var kit = map.Part.First(x => map.PartNeed.ContainsKey(x.Value) && x.Key >> 32 == 14);
        uint rival = map.Rival.Min(), stranger = map.Enemy.Keys.Where(k => !map.Rival.Contains(k)).Min();
        var renamed = map.RaceName.First(n => n.Key != n.Value && !map.SeriesLen.Contains(n.Key) && !n.Value.Contains("_zz"));

        var p = new byte[SpecIISave.BetaPayload];
        for (var i = 0; i < 1000; i++)
        {
            Put64(p, 0xB920 + 0x20 * i, None);
            Put64(p, 0xB920 + 0x20 * i + 0x18, 0x0001FFFF);
        }
        Record(p, 0, Id(0, altezza), 3);       // developed, its slot written
        Record(p, 1, Id(0, 876), 3 | 4 << 2);  // being driven
        Record(p, 2, Id(0, 915), 3);           // developed, its slot unreadable
        Put32(p, 0x13620, 1);
        Put32(p, 0x13624, Key);
        Put32(p, 0x13638, 5);
        Car(876, 4, -300000f, drop, Id(29, wheel)).CopyTo(p, 0x1363C);
        Put64(p, 0x1363C + 8, Id(38, stranger));  // the note of a prize row only Spec II has
        Put64(p, 0x1363C + 0x88, kit.Key);        // a turbo kit Z-tune has only with the disc
        Put64(p, 0x1363C + 0x4B8, Id(29, noModel));

        Put32(p, 0x270, 3); // the diary: the car bought, a race on a lost row, a run on a time trial course
        Put32(p, 0x270 + 0xB6A4, 2453462 + 3);
        p[0x274] = 1;
        Put64(p, 0x274 + 8, Id(0, altezza));
        p[0x284] = 3;
        Put64(p, 0x284 + 8, Id(35, map.RaceKey.First(r => r.Value == 0xFFFFFFF0).Key));
        p[0x294] = 8;
        Put64(p, 0x294 + 8, Id(34, 180));

        for (var i = 0; i < 768; i++) Put32(p, 0x13B40 + 4 * i, 0xFFF0);
        Put32(p, 0x13B40 + 4 * moved.Key, 0x00050002);
        Put32(p, 0x13B40 + 4 * modRace.Key, 0x00010F02);
        Put32(p, 0x13B40 + 4 * lost, 0x00030002);
        Put32(p, 0x13B40 + 4 * counted, 0x00090002);
        Put32(p, 0x13B40 + 4 * mission, 0x000B0002);

        for (var i = 0; i < 128; i++)
        {
            Put64(p, 0x14740 + 0x238 * i, None);
            for (var k = 0; k < 10; k++) Put32(p, 0x14740 + 0x238 * i + 8 + 0x30 * k, 0x157529FF);
        }
        Course(p, 0, 10, 0, None);
        Course(p, 1, 67, 60000, Id(0, 915));
        Course(p, 2, 178, 59000, Id(0, 915));
        Course(p, 3, 180, 58000, Id(0, altezza));

        p.AsSpan(0x36240, 0x2400).Fill(0xFF);
        Put64(p, 0x36240, Id(0, altezza));
        Put64(p, 0x38240, Id(34, 10));
        Put64(p, 0x38248, Id(34, 180));
        Put64(p, 0x38250, Id(0, 180)); // (the cut form)

        foreach (var (at, ids) in new[] { (0x38650, new[] { Id(0, altezza) }), (0x38760, new[] { Id(34, 178), Id(34, 10), Id(34, 177) }) })
        {
            Put32(p, at, 30);
            Put32(p, at + 4, (uint)ids.Length);
            for (var i = 0; i < 32; i++) Put64(p, at + 8 + 8 * i, i < ids.Length ? ids[i] : None);
        }
        foreach (var bit in new[] { 34, 164, 165, 166, 170, 0x364 }) Put32(p, 0x38870 + 4 * (bit >> 5), U32(p, 0x38870 + 4 * (bit >> 5)) | 1u << (bit & 31));
        System.Text.Encoding.ASCII.GetBytes(renamed.Key).CopyTo(p, 0x388F0);
        p[0x388F0 + 0x20] = 1;
        Put64(p, 0x388F0 + 0x28, Id(0, altezza));
        for (var k = 1; k < 6; k++) Put64(p, 0x388F0 + 0x28 + 16 * k, k == 1 ? Id(38, rival) : Id(38, stranger));
        p[0x38980] = 2;
        Put32(p, 0x389A0, 3);
        Put32(p, 0x389B0, 0x1228);
        Put32(p, 0x389B0 + 0x1140, 0x37A); // manual in Spec II
        Put32(p, 0x39D54, 3);
        Put32(p, 0x39BE0, 6); // game zone CN
        Put32(p, 0x389B0 + 4, 2);  // a language the US disc has no texts for
        Put32(p, 0x39B0C, 12);     // an arcade tuner chosen
        // where the menus were: project, page, stack
        System.Text.Encoding.ASCII.GetBytes("gtmode").CopyTo(p, 0x3A020);
        System.Text.Encoding.ASCII.GetBytes("HomeRoot").CopyTo(p, 0x3A040);
        var stack = System.Text.Encoding.ASCII.GetBytes("TopRoot\0ExtremeHall\0hall.swf\0ExtremeHallEvents\00\0");
        Put32(p, 0x3A060, (uint)stack.Length);
        stack.CopyTo(p, 0x3A064);

        Seal(p);

        var index = new byte[0x40];
        Put32(index, 4, 1234567);
        Put32(index, 0x2C, 5);
        Put32(index, 0x30, 6);
        Put32(index, 0x38, Key);
        Put32(index, 0x3C, 99);
        var garage = new byte[SpecIISave.BetaGarage];
        SpecIISave.EncryptIndex(index, Key, beta: true).CopyTo(garage, 0);
        var developed = new byte[SpecIISave.BetaSlot - 8];
        Car(altezza, 0, 3000000f, Id(12, 2208), None).CopyTo(developed, 0);
        SpecIISave.EncryptSlot(developed, Key, 0, 42, SpecIISave.BetaCar, beta: true).CopyTo(garage, 0x40);

        var card = Path.Combine(dir, "spec2");
        var save = Path.Combine(card, Saves.SpecIISave);
        Directory.CreateDirectory(save);
        var data = SpecIISave.EncryptData(p, Nonce, beta: true);
        File.WriteAllBytes(Path.Combine(save, Saves.SpecIISave), data);
        File.WriteAllBytes(Path.Combine(save, "garage"), garage);

        var outCard = Path.Combine(dir, "ztune");
        var result = SpecIISave.Convert(card, outCard); // (the card's folder will do)
        Same(true, File.ReadAllBytes(Path.Combine(save, Saves.SpecIISave)).SequenceEqual(data), "the source is left alone");
        Same(true, File.ReadAllBytes(Path.Combine(save, "garage")).SequenceEqual(garage), "and its garage");

        var file = File.ReadAllBytes(Path.Combine(result.SaveDir, Saves.Gt4Save));
        Same(SpecIISave.RetailFile, file.Length, "the data file's size");
        var opened = SpecIISave.DecryptData(file, beta: false);
        Same(true, opened != null, "GT4 opens the data file");
        if (opened is not var (r, nonce)) return;
        Same(Nonce, nonce, "the nonce");
        Same(0xFF60BAD3, U32(r, 0), "magic");
        Same(unchecked((uint)-(SpecIISave.RetailGame - 0x10)), U32(r, 4), "length");
        Same(SpecIISave.Crc32(r.AsSpan(0x10, SpecIISave.RetailGame - 0x10)), U32(r, 8), "checksum");

        var g = File.ReadAllBytes(Path.Combine(result.SaveDir, "garage"));
        Same(SpecIISave.RetailGarage, g.Length, "the garage file's size");
        var head = SpecIISave.DecryptIndex(g[..0x40], Key, beta: false);
        Same(1234567u, U32(head, 4), "money");
        Same(Key, U32(head, 0x38), "key");

        Same(Id(0, mine), U64(r, 0xB8E0), "record 0: the car's Z-tune key");
        Same(4u, U32(r, 0xB8E0 + 8) >> 2 & 0x7F, "record 0: the same paint under its Z-tune number");
        Same(0xA6000000u | 50 << 10, U32(r, 0xB8E0 + 0x18), "record 0: half the oil used, no race number");
        Same(1u, U32(r, 0xB8E0 + 0x40 + 8) & 3, "record 2: comes back as bought");
        Same(0u, U32(r, 0xB8E0 + 0x20 + 0x18), "record 1: no oil mark on the driven car");

        var (slot, _, check) = SpecIISave.DecryptSlot(g[0x40..(0x40 + SpecIISave.RetailSlot)], Key, 0, beta: false);
        Same(SpecIISave.Crc32(slot.AsSpan(0, SpecIISave.RetailCar)), check, "slot 0 opens");
        Same(Id(0, mine), U64(slot, 0), "slot 0: car");
        Same(Id(42, mine), U64(slot, 0x10), "slot 0: its paint set");
        Same((byte)4, slot[0x18], "slot 0: paint");
        Same(Id(12, 2208), U64(slot, 0x178 + 0x38), "slot 0: the second sheet's engine");
        Same((byte)0, slot[0x169], "slot 0: nothing past GT4's sheet");

        Same(map.Stock[876].Any(s => s >> 32 == 12) ? map.Stock[876].First(s => s >> 32 == 12) : None, U64(r, 0x135FC + 0x38), "the missing engine");
        Same(Id(29, wheel), U64(r, 0x135FC + 0x468), "the wheel only Spec II has stays");
        Same(None, U64(r, 0x135FC + 0x470), "the one with no model doesn't");
        Same(map.PartNeed[kit.Value].To, U64(r, 0x135FC + 0x88), "the kit that needs the disc: the nearest one");
        Same(None, U64(r, 0x135FC + 8), "no note of a prize row");
        Same(Id(38, rival), U64(r, 0x38870 + 0x38), "championship: Spec II's own rival");
        Same(Id(0, map.Enemy[stranger]), U64(r, 0x38870 + 0x48), "championship: another is its plain car");
        Same(2u, U32(r, 0x39AF0), "game zone");
        Same(1u, U32(r, 0x38934), "language");
        Same(0u, U32(r, 0x39A84), "no arcade tuner");

        Same(3u, U32(r, 0x230), "diary entries");
        Same(Id(0, mine), U64(r, 0x234 + 8), "diary: the car");
        Same((byte)4, r[0x235], "diary: its paint");
        Same(Id(35, 0xFFFFFFF0), U64(r, 0x244 + 8), "diary: a race there is none of");
        Same(Id(34, 10), U64(r, 0x254 + 8), "diary: the course itself");

        Same(0x00050002u, U32(r, 0x13AC0 + 4 * moved.Value), "a race that moved");
        var events = File.ReadAllText(result.ModEvents!);
        foreach (var line in new[] { $"{modRace.Value}=00010F02", $"{map.RaceLost[lost]}=00030002", "usl0m0035=000B0002" })
            Same(true, events.Contains("\r\n" + line + "\r\n"), "modevents.ini: " + line);
        Same(true, events.EndsWith("\r\n[prizes]\r\nspecii=1\r\n", StringComparison.Ordinal), "modevents.ini: prizes given");
        Same(true, File.Exists(Path.Combine(result.SaveDir, "icon.sys")), "a save without icon.sys gets one");

        Same(Id(34, 10), U64(r, 0x146C0), "course 10 first");
        Same(58000u, U32(r, 0x146C0 + 8), "with the time trial's time");
        Same(Id(0, mine), U64(r, 0x146C0 + 16), "and its car");
        Same(Id(34, 67), U64(r, 0x146C0 + 0x238), "then course 67");
        Same(60000u, U32(r, 0x146C0 + 0x238 + 8), "which keeps its own");
        Same(None, U64(r, 0x146C0 + 2 * 0x238), "then nothing");

        var cars = Enumerable.Range(0, 1024).Select(i => U64(r, 0x361C0 + 8 * i)).ToList();
        Same(true, cars.SequenceEqual(map.CarList.Select(k => (ulong)k).Append(mine).Order().Concat(Enumerable.Repeat(None, 1023 - map.CarList.Count))), "cars available");
        Same(Id(34, 10), U64(r, 0x381C0), "courses available");
        Same(None, U64(r, 0x381C8), "and no time trial course");
        Same(Id(0, mine), U64(r, 0x385D0 + 8), "favourite car");
        Same(2u, U32(r, 0x386E0 + 4), "favourite courses");
        Same(Id(34, 67), U64(r, 0x386E0 + 8), "the time trial course as the course itself");
        Same(Id(34, 10), U64(r, 0x386E0 + 16), "and the other");

        bool Had(int bit) => (U32(r, 0x387F0 + 4 * (bit >> 5)) >> (bit & 31) & 1) != 0;
        Same(true, Had(164) && Had(165) && Had(180) && Had(0x364), "prizes: missions 1-10, 11-20, the eight cylinders, the first timed one");
        Same(false, Had(34) || Had(166), "and no others at their Spec II places");

        Same(renamed.Value, System.Text.Encoding.ASCII.GetString(r, 0x38870, 0x20).TrimEnd('\0'), "championship");
        Same(Id(0, mine), U64(r, 0x38870 + 0x28), "championship: the player's car");
        Same((byte)0, r[0x38900], "used cars");
        Same(3u, U32(r, 0x38920), "used car week");
        Same(0x11C0u, U32(r, 0x38930), "options size");
        Same(0u, U32(r, 0x399F0), "manual");
        Same(0x3FAu, U32(r, 0x39A68), "race display");
        Same(2u, U32(r, 0x39A24), "split screen laps");
        Same(1u, U32(r, 0x39C64), "LAN machines");
        Same(true, r.AsSpan(0x39F30, 0x144).SequenceEqual(p.AsSpan(0x3A020, 0x144)), "the championship's menu stack");

        var codes = string.Join(" ", result.Report.Select(n => n.Code));
        foreach (var code in new[] { "car-restocked", "wheel-removed", "wheel-needs-disc", "part-needs-disc", "rivals-need-disc", "game-zone", "enemy-row", "events-in-modevents", "events-lost", "lap-record-moved", "lap-record-dropped", "course-dropped",
            "prizes-lost", "championship-laps", "used-cars", "lap-multiplier", "diary-unnamed", "diary-course", "favourite-course", "stays-behind",
            "favourite-course-dropped", "language", "options-dropped", "completion", "arcade-open" })
            Same(true, codes.Split(' ').Contains(code), "report: " + code);
        Same(1234567L, result.Summary.Credits, "summary: credits");
        Same(3, result.Summary.Cars, "summary: cars");
        Same(4, result.Summary.Days, "summary: days");
        Same(3, result.Summary.LapRecords, "summary: lap records");
        // (a retail race that moved 5 and another 9, a Spec II event's 1, mission 35 11; Z-tune's total has the retail ones)
        Same(26, result.Summary.ASpecPoints, "summary: A-spec points");
        Same(14, result.Summary.ASpecPointsZTune, "summary: A-spec points in Z-tune");
        Same(4, result.Summary.RacesWon, "summary: races won");

        // the same input gives the same files; a card with a save isn't written over unasked
        var again = SpecIISave.Convert(save, Path.Combine(dir, "again"));
        Same(true, File.ReadAllBytes(Path.Combine(again.SaveDir, "garage")).SequenceEqual(g), "the same garage again");
        Same("That memory card already holds a GT4 save: it isn't written over.", Message(() => SpecIISave.Convert(save, outCard)), "not written over");
        Same(false, Refused(() => SpecIISave.Convert(save, outCard, Over)), "unless asked");
        Same(true, Refused(() => SpecIISave.Read(result.SaveDir)), "a GT4 save is refused");

        Cleared(dir, map, p);
        Writing(dir, card, save, data, garage);
        BadIds(dir, save, p);

        data[100] ^= 1;
        File.WriteAllBytes(Path.Combine(save, Saves.SpecIISave), data);
        Same(true, Refused(() => SpecIISave.Read(save)), "a damaged file is refused");
        File.WriteAllBytes(Path.Combine(save, Saves.SpecIISave), data[..1000]);
        Same(true, Refused(() => SpecIISave.Read(save)), "a short one too");
    }

    // no championship: the menus start fresh. No favourite course left: the limit goes. Cars to be told of
    static void Cleared(string dir, SpecIISave.IdMap map, byte[] good)
    {
        var save = Path.Combine(dir, "cleared", Saves.SpecIISave);
        Directory.CreateDirectory(save);
        var from = Path.Combine(dir, "spec2", Saves.SpecIISave);
        File.Copy(Path.Combine(from, "garage"), Path.Combine(save, "garage"));
        var p = (byte[])good.Clone();
        p[0x388F0 + 0x20] = 0;
        Favourite(p, 0x38760, Id(34, 177));
        Put32(p, 0x389B0 + 0x10E4, 1); // favourite courses only
        Record(p, 1, Id(0, map.NeedsDisc.Keys.Min()), 3);
        Record(p, 3, Id(0, 999999), 1);
        var (r, result) = Converted(save, p, Path.Combine(dir, "cleared", "card"));
        Same(uint.MaxValue, U32(r, 0x39F70), "menus start fresh");
        Same(0u, U32(r, 0x386E0 + 4), "no favourite course");
        Same(0u, U32(r, 0x39A14), "nor the limit to them");
        foreach (var code in new[] { "driving-needs-disc", "car-needs-disc", "unknown-car" })
            Same(true, result.Report.Any(n => n.Code == code), "report: " + code);

        p[0x388F0 + 0x20] = 1; // a championship, but no menu stack saved
        Put32(p, 0x3A060, uint.MaxValue);
        (r, result) = Converted(save, p, Path.Combine(dir, "cleared", "card2"));
        Same(true, r.AsSpan(0x39F30, 0x40).IndexOfAnyExcept((byte)0) < 0 && U32(r, 0x39F70) == uint.MaxValue, "menus start fresh with no stack saved");
    }

    static SpecIISave.Options Over => new() { Overwrite = true };

    // every file and folder of a card, with what the files hold
    static string State(string card) => !Directory.Exists(card) ? "no card" : string.Join("\n", Directory
        .EnumerateFileSystemEntries(card, "*", SearchOption.AllDirectories).Order(StringComparer.Ordinal)
        .Select(f => Path.GetRelativePath(card, f) + (File.Exists(f) ? " " + SpecIISave.Crc32(File.ReadAllBytes(f)) : "")));

    static void Writing(string dir, string card, string save, byte[] data, byte[] garage)
    {
        // nothing goes into the save or the card read from
        var there = State(card);
        foreach (var (given, to) in new[] { (save, save), (save, Path.Combine(save, "new")), (save, card), (card, card), (card, Path.Combine(card, "new")) })
            Same("The new save can't go into the Spec II save or its memory card.", Message(() => SpecIISave.Convert(given, to, Over)), "refused: " + to);
        Same(there, State(card), "the Spec II card as it was");

        const string cant = "That folder can't be used for the new memory card.";
        var file = Path.Combine(dir, "a file");
        File.WriteAllText(file, "x");
        foreach (var bad in new[] { "", "a\0b", file, Path.Combine(file, "card") })
            Same(cant, Message(() => SpecIISave.Convert(save, bad)), "no card there");

        var old = Path.Combine(dir, "old");
        var events = Path.Combine(old, "modevents.ini");
        Directory.CreateDirectory(old);
        File.WriteAllText(events, "theirs");
        Same("That memory card already holds mod event results (modevents.ini): they aren't written over.",
            Message(() => SpecIISave.Convert(save, old)), "a card with results alone");

        // a write that fails leaves the card as it was, wherever it fails
        var folder = Path.Combine(old, Saves.Gt4Save);
        Directory.CreateDirectory(folder);
        File.WriteAllText(Path.Combine(folder, Saves.Gt4Save), "the old save");
        File.WriteAllText(Path.Combine(folder, "garage"), "the old garage");
        var before = State(old);
        foreach (var at in new[] { Saves.Gt4Save, "modevents.ini" })
        {
            SpecIISave.Committing = name => { if (name == at) throw new IOException("full"); };
            Same(true, Message(() => SpecIISave.Convert(save, old, Over)).StartsWith("The new save couldn't be written, and the memory card is as it was"), "fails at " + at);
            Same(before, State(old), "the old card after failing at " + at);
            var fresh = Path.Combine(dir, "fresh", "card");
            Same(true, Refused(() => SpecIISave.Convert(save, fresh)), "a new card fails too");
            Same(false, Directory.Exists(Path.Combine(dir, "fresh")), "and leaves nothing");
            SpecIISave.Committing = null;
        }
        if (OperatingSystem.IsWindows())
            foreach (var locked in new[] { Path.Combine(folder, "garage"), events })
            {
                using (new FileStream(locked, FileMode.Open, FileAccess.Read, FileShare.Read))
                    Same(true, Refused(() => SpecIISave.Convert(save, old, Over)), "an open file");
                Same(before, State(old), "the old card after an open file");
            }

        // read-only files are replaced when asked; a cut-off conversion's leftovers are tidied
        File.SetAttributes(events, FileAttributes.ReadOnly);
        File.SetAttributes(Path.Combine(folder, "garage"), FileAttributes.ReadOnly);
        Directory.CreateDirectory(Path.Combine(old, ".converting-123"));
        File.WriteAllText(Path.Combine(old, ".converting-123", "half"), "x");
        var done = SpecIISave.Convert(save, old, Over);
        Same(true, File.ReadAllText(done.ModEvents).Contains("[prizes]"), "replaced");
        Same(SpecIISave.RetailGarage, (int)new FileInfo(Path.Combine(done.SaveDir, "garage")).Length, "its garage too");
        Same(2, Directory.EnumerateFileSystemEntries(old).Count(), "the save and modevents.ini, nothing else");

        // cut off after the old save was moved aside: it comes back before anything else is done
        Directory.CreateDirectory(Path.Combine(old, ".replaced-123"));
        Directory.Move(done.SaveDir, Path.Combine(old, ".replaced-123", Saves.Gt4Save));
        Same(true, Refused(() => SpecIISave.Convert(save, old)), "the old save is back, so not written over");
        Same(true, File.Exists(Path.Combine(done.SaveDir, "garage")), "back");

        // other folders go in with the save; one the card has is left alone
        var extra = Path.Combine(dir, "extra");
        Directory.CreateDirectory(Path.Combine(extra, "HAS"));
        var report = new SpecIISave.ReportList();
        var saved = new List<(string, byte[])> { (Saves.Gt4Save + "/garage", [1]), ("modevents.ini", [2]) };
        var more = new List<(string, byte[])> { ("NEW/data", [3]), ("HAS/data", [4]) };
        SpecIISave.Committing = name => { if (name == "modevents.ini") throw new IOException("full"); };
        there = State(extra);
        Same(true, Refused(() => SpecIISave.Commit(extra, saved, more, false, report)), "with more folders, failing");
        Same(there, State(extra), "none of them is left");
        SpecIISave.Committing = null;
        SpecIISave.Commit(extra, saved, more, false, report);
        Same(true, File.Exists(Path.Combine(extra, "NEW", "data")), "the other folder");
        Same(false, File.Exists(Path.Combine(extra, "HAS", "data")), "not into one that was there");
        Same(true, report.Notes().Any(n => n.Code == "card-has-file"), "reported");

        // what stays behind is counted when the card was given
        foreach (var name in new[] { "BASCUS-97436R0000001", "BASCUS-97436R0000002", "BASCUS-97436B0000001", "BASCUS-97436LSTRPLAY", "BASCUS-97436P0000001" })
            Directory.CreateDirectory(Path.Combine(card, name));
        Same(true, Stays(SpecIISave.Convert(card, Path.Combine(dir, "counted"))).Contains("2 replays, 1 ghost and the replay play list"), "counted");
        Same(true, Stays(SpecIISave.Convert(save, Path.Combine(dir, "uncounted"))).Contains("Only the save's own folder was read"), "only the save given");

        // the card's slide show list goes in with the save, or not at all
        var slides = Path.Combine(card, "BASCUS-97436LSTSLIDE");
        Directory.CreateDirectory(slides);
        File.WriteAllBytes(Path.Combine(slides, "BASCUS-97436LSTSLIDE"), new byte[0xCC0]);
        var with = Path.Combine(dir, "slides");
        SpecIISave.Committing = name => { if (name == "modevents.ini") throw new IOException("full"); };
        Same(true, Refused(() => SpecIISave.Convert(card, with)), "failing with a slide show list");
        SpecIISave.Committing = null;
        Same(false, Directory.Exists(with), "nothing is left of it");
        SpecIISave.Convert(card, with);
        Same(true, File.Exists(Path.Combine(with, "BASCUS-97328LSTSLIDE", "BASCUS-97328LSTSLIDE")), "the slide show list comes along");
    }

    static string Stays(SpecIISave.Result result) => result.Report.First(n => n.Code == "stays-behind").Text;

    // a table number of none of the game's, everywhere an id is copied
    static void BadIds(string dir, string save, byte[] good)
    {
        const ulong bad = 0x0000FFFF00000001;
        var p = (byte[])good.Clone();
        foreach (var at in new[] { 0xB920, 0x1363C, 0x1363C + 8, 0x1363C + 0x10, 0x1363C + 0x4B0, 0x14740 + 0x238, 0x14740 + 2 * 0x238 + 16,
            0x26340, 0x26340 + 16, 0x36248, 0x38258, 0x38650 + 8, 0x38760 + 8, 0x388F0 + 0x58 })
            Put64(p, at, bad);
        Seal(p);
        File.WriteAllBytes(Path.Combine(save, Saves.SpecIISave), SpecIISave.EncryptData(p, Nonce, beta: true));
        var result = SpecIISave.Convert(save, Path.Combine(dir, "bad"));
        var r = SpecIISave.DecryptData(File.ReadAllBytes(Path.Combine(result.SaveDir, Saves.Gt4Save)), beta: false)!.Value.Payload;
        var found = Enumerable.Range(0, r.Length / 8).Count(i => U64(r, 8 * i) == bad) + Enumerable.Range(0, (r.Length - 4) / 8).Count(i => U64(r, 4 + 8 * i) == bad);
        Same(0, found, "no bad id in the new save");
        Same(true, result.Report.Any(n => n.Code == "bad-id"), "and they are reported");
    }

    static void Seal(byte[] p)
    {
        Put32(p, 0, 0xFF60BAD3);
        Put32(p, 4, unchecked((uint)-(SpecIISave.BetaGame - 0x10)));
        Put32(p, 8, SpecIISave.Crc32(p.AsSpan(0x10, SpecIISave.BetaGame - 0x10)));
    }

    static string Message(Func<object> work)
    {
        try { work(); return "done"; }
        catch (SpecIISave.SaveException e) { return e.Message; }
    }

    static bool Refused(Func<object> work)
    {
        try { work(); return false; }
        catch (SpecIISave.SaveException) { return true; }
    }
}
