using System.Buffers.Binary;
using System.Diagnostics;
using System.Text;
using GT4Launcher;

static class SaveInfoTests
{
    static void Put32(byte[] b, int at, uint v) => BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(at), v);
    static void Put64(byte[] b, int at, ulong v) => BinaryPrimitives.WriteUInt64LittleEndian(b.AsSpan(at), v);
    static void Put16(byte[] b, int at, ushort v) => BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(at), v);

    public static void Run(Action<object, object, string> same)
    {
        var dir = Directory.CreateTempSubdirectory("gt4saveinfo").FullName;
        try
        {
            // Missing save returns null
            same(true, SaveInfo.Read(dir, vspec: true) is null, "missing save returns null");

            var saveDir = Path.Combine(dir, Saves.Gt4Save);
            Directory.CreateDirectory(saveDir);

            // Build a valid retail GT4 save payload + garage index
            var payload = new byte[SpecIISave.RetailPayload];
            Put32(payload, 0, SpecIISave.Magic);
            Put32(payload, 4, unchecked((uint)-(SpecIISave.RetailGame - 0x10)));
            Encoding.Latin1.GetBytes("Rygar").CopyTo(payload, 0x10);
            // Day 15 (elapsed = 14 -> week 2 -> 16 APR -> Mazda, BMW, TVR)
            Put32(payload, 0xB8D4, (uint)(SpecIISave.DayZero + 14));

            // Two cars in garage, riding slot 0: pick first car in SharedMap
            var carEntry = SpecIISave.SharedMap.CarName.First(kv => !SpecIISave.SharedMap.Car.ContainsKey(kv.Key) && kv.Value.Length > 0);
            uint carKey = carEntry.Key;
            Put64(payload, 0xB8E0 + 0x20 * 0, carKey);
            Put32(payload, 0xB8E0 + 0x20 * 0 + 8, 1); // occupied
            Put64(payload, 0xB8E0 + 0x20 * 1, carKey);
            Put32(payload, 0xB8E0 + 0x20 * 1 + 8, 1); // occupied
            Put32(payload, 0x135E0, 0); // riding index 0
            const uint garageKey = 0x12345678u;
            Put32(payload, 0x135E4, garageKey);

            // Mark every race slot as NoResult, then mark 3 counted races won with 200 A-spec points each
            for (var i = 0; i < 768; i++)
                Put32(payload, 0x13AC0 + 4 * i, SpecIISave.NoResult);
            for (var k = 0; k < 3; k++)
            {
                var idx = SpecIISave.SharedMap.CountZ[k];
                Put32(payload, 0x13AC0 + 4 * idx, (200u << 16) | 0u); // result=0 (1st), a-spec=200
            }

            // Populate B-spec experience table at +0xA4 (half-filled -> ~5000)
            for (var i = 0; i < 64; i++)
            {
                Put16(payload, 0xA4 + i * 2, 512);
                Put16(payload, 0xA4 + (i + 64) * 2, 512);
                Put16(payload, 0xA4 + (i + 128) * 2, 128);
            }

            // Finalize payload CRC32
            Put32(payload, 8, SpecIISave.Crc32(payload.AsSpan(0x10, SpecIISave.RetailGame - 0x10)));

            // Write encrypted retail BASCUS-97328GAMEDATA
            File.WriteAllBytes(Path.Combine(saveDir, Saves.Gt4Save), SpecIISave.EncryptData(payload, 0xCAFEBABEu, beta: false));

            // Write encrypted garage index block (credits = 123,456)
            var index = new byte[0x40];
            Put32(index, 0, 0);
            Put32(index, 4, 123456);
            File.WriteAllBytes(Path.Combine(saveDir, "garage"), SpecIISave.EncryptIndex(index, garageKey, beta: false));

            // Warm SharedMap once, then measure direct save read speed
            _ = SpecIISave.SharedMap;
            var sw = Stopwatch.StartNew();
            var z = SaveInfo.Read(dir, vspec: true);
            sw.Stop();
            same(true, z is not null, "valid save read");
            same(true, sw.ElapsedMilliseconds < 250, $"SaveInfo.Read fast ({sw.ElapsedMilliseconds} ms)");
            same("Rygar's Garage", z!["garage"], "garage name");
            same("123,456", z["money"], "credits");
            same("15", z["days"], "days");
            same("16 APR", z["date"], "calendar date");
            same("Mazda, BMW, TVR", z["sale"], "Z-tune week 2 sale");
            same("2", z["cars"], "garage car count");
            same(carEntry.Value.Replace('`', '\''), z["car"], "riding car name");
            same("600", z["aspec"], "A-spec points");
            var wantTenths = 3 * 1000 / SpecIISave.SharedMap.CountZ.Count;
            same($"{wantTenths / 10}.{wantTenths % 10} %", z["complete"], "completion %");
            same(true, int.Parse(z["bspec"]) > 0, "B-spec skill > 0");

            // Without vspec or with evo_off = sales: no sale line
            var orig = SaveInfo.Read(dir, vspec: false)!;
            same(false, orig.ContainsKey("sale"), "original has no sale");
            var noSales = SaveInfo.Read(dir, vspec: true, evoOff: "other,sales")!;
            same(false, noSales.ContainsKey("sale"), "evo_off=sales hides sale");

            // infinite_money cheat in cheats.ini lifts credits to 99,999,999
            File.WriteAllText(Path.Combine(dir, "cheats.ini"), "[cheats]\ninfinite_money=1\n");
            same("99,999,999", SaveInfo.Read(dir, vspec: false)!["money"], "infinite_money cheat");

            // BspecSkill bounds check
            same(0, SaveInfo.BspecSkill(new byte[0x180]), "empty B-spec table is 0");
            var maxed = new byte[0x180];
            for (var i = 0; i < 0x180; i += 2) Put16(maxed, i, 60000);
            same(10000, SaveInfo.BspecSkill(maxed), "max B-spec capped at 10000");

            // Corrupt save returns null cleanly
            var bad = File.ReadAllBytes(Path.Combine(saveDir, Saves.Gt4Save));
            bad[100] ^= 0xFF;
            File.WriteAllBytes(Path.Combine(saveDir, Saves.Gt4Save), bad);
            same(true, SaveInfo.Read(dir, vspec: true) is null, "corrupt save returns null");
        }
        finally
        {
            Directory.Delete(dir, true);
        }
    }
}
