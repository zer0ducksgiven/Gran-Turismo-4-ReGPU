using System.Buffers.Binary;
using System.Globalization;
using System.Text;

namespace GT4Launcher;

/// <summary>
/// Reads a retail GT4 save (BASCUS-97328GAMEDATA) directly in a few milliseconds so the launcher's Home page shows the
/// career's figures (credits, days, date, completion, A-spec, B-spec, car count, driver's garage name, riding car and
/// Z-tune's weekly sales) immediately, without waiting for a hidden game run.
///
/// The offsets and ciphers are the same retail layout SpecIISave.cs writes (func_001D4D10, func_0043B168, func_0042F578,
/// func_00435A90, func_004680D8). A damaged or unreadable save returns null and the launcher falls back cleanly.
/// </summary>
public static class SaveInfo
{
    static readonly string[] Months = ["JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"];

    // Z-tune's dealership discount rotation (src/game/runtime/vspec_car.c, g_vc_sales): three makers per week, 10-week cycle.
    static readonly string[] Sales =
    [
        "Nissan", "Volkswagen", "Dodge", "Honda", "Alfa Romeo", "Volvo",
        "Mazda", "BMW", "TVR", "Toyota", "Peugeot", "Chevrolet",
        "Subaru", "Audi", "Lotus", "Mitsubishi", "Renault", "Ford",
        "Suzuki", "Mercedes-Benz", "Hyundai", "Lexus", "Fiat", "Chrysler",
        "Daihatsu", "Opel", "Jaguar", "Acura", "Citroen", "Pontiac",
    ];

    static uint U32(ReadOnlySpan<byte> b, int at) => BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
    static ulong U64(ReadOnlySpan<byte> b, int at) => BinaryPrimitives.ReadUInt64LittleEndian(b[at..]);
    static ushort U16(ReadOnlySpan<byte> b, int at) => BinaryPrimitives.ReadUInt16LittleEndian(b[at..]);

    /// <summary>Home's career figures from the card folder at <paramref name="cardDir"/>, or null if there is no readable GT4 save.</summary>
    public static Dictionary<string, string>? Read(string cardDir, bool vspec, string evoOff = "")
    {
        try
        {
            var saveDir = Path.Combine(cardDir, Saves.Gt4Save);
            var dataPath = Path.Combine(saveDir, Saves.Gt4Save);
            var garagePath = Path.Combine(saveDir, "garage");
            if (!File.Exists(dataPath) || !File.Exists(garagePath)) return null;
            if (new FileInfo(dataPath).Length != SpecIISave.RetailFile) return null;

            var data = File.ReadAllBytes(dataPath);
            if (SpecIISave.DecryptData(data, beta: false) is not { } dec) return null;
            var p = dec.Payload;
            if (p.Length < SpecIISave.RetailGame || U32(p, 0) != SpecIISave.Magic) return null;
            if (U32(p, 4) != unchecked((uint)-(SpecIISave.RetailGame - 0x10))) return null;
            if (U32(p, 8) != SpecIISave.Crc32(p.AsSpan(0x10, SpecIISave.RetailGame - 0x10))) return null;

            // Only the first 0x40 bytes of `garage` are needed for the index block (credits).
            var indexRaw = new byte[0x40];
            using (var gf = File.OpenRead(garagePath))
                if (gf.Read(indexRaw, 0, 0x40) != 0x40) return null;
            var key = U32(p, 0x135E4);
            var index = SpecIISave.DecryptIndex(indexRaw, key, beta: false);

            var words = new Dictionary<string, string>(StringComparer.Ordinal);

            // Driver name -> "<name>'s Garage"
            var nameSpan = p.AsSpan(0x10, 0x20);
            var nul = nameSpan.IndexOf((byte)0);
            var driver = Encoding.Latin1.GetString(nul < 0 ? nameSpan : nameSpan[..nul]).Trim();
            if (driver.Length > 0) words["garage"] = driver + "'s Garage";

            // Credits (respecting the card's infinite_money cheat, as func_0043AF68 does)
            var money = (long)((ulong)U32(index, 0) << 32 | U32(index, 4));
            if (Cheats.Load(cardDir).Money && money < 99_999_999) money = 99_999_999;
            if (money >= 0) words["money"] = money.ToString("N0", CultureInfo.InvariantCulture);

            // Days, calendar date (day 1 = 2 APR 2005), and Z-tune's weekly dealership sale
            var elapsed = Math.Max(0, (int)U32(p, 0xB8D4) - SpecIISave.DayZero);
            words["days"] = (elapsed + 1).ToString(CultureInfo.InvariantCulture);
            var date = new DateOnly(2005, 4, 2).AddDays(elapsed);
            words["date"] = $"{date.Day} {Months[date.Month - 1]}";
            if (vspec && !evoOff.Split(',', StringSplitOptions.TrimEntries).Contains("sales", StringComparer.OrdinalIgnoreCase))
            {
                var first = elapsed / 7 % 10 * 3;
                words["sale"] = $"{Sales[first]}, {Sales[first + 1]}, {Sales[first + 2]}";
            }

            // Garage car count and currently driven car
            var cars = 0;
            for (var i = 0; i < 1000; i++)
                if ((U32(p, 0xB8E0 + 0x20 * i + 8) & 1) != 0)
                    cars++;
            words["cars"] = cars.ToString(CultureInfo.InvariantCulture);

            var map = SpecIISave.SharedMap;
            var riding = (int)U32(p, 0x135E0);
            if (riding is >= 0 and < 1000 && (U32(p, 0xB8E0 + 0x20 * riding + 8) & 1) != 0)
            {
                var carId = U64(p, 0xB8E0 + 0x20 * riding);
                var carKey = (uint)carId;
                var name = map.SpecCar.TryGetValue(carKey, out var sk)
                    ? map.CarName.GetValueOrDefault(sk, "")
                    : map.CarName.GetValueOrDefault(carKey, "");
                if (name.Length > 0) words["car"] = name.Replace('`', '\'');
            }

            // A-spec points & completion % (getRaceEventRecordStatistics: tenths of a percent, truncated)
            int won = 0, aspec = 0;
            foreach (var idx in map.CountZ)
            {
                var w = U32(p, 0x13AC0 + 4 * idx);
                if (w == SpecIISave.NoResult) continue;
                if ((w >> 4 & 15) == 0) won++;
                aspec += (int)(w >> 16 & 0xFF);
            }
            var tenths = map.CountZ.Count > 0 ? won * 1000 / map.CountZ.Count : 0;
            words["complete"] = $"{tenths / 10}.{tenths % 10} %";
            words["aspec"] = aspec.ToString(CultureInfo.InvariantCulture);

            // B-spec skill level (func_004680D8 on the 0x180-byte experience table at +0xA4)
            words["bspec"] = BspecSkill(p.AsSpan(0xA4, 0x180)).ToString(CultureInfo.InvariantCulture);

            return words;
        }
        catch
        {
            return null;
        }
    }

    // Exact port of func_004680D8 (D_00623E40 = [8, 9, 10, 11, 12, 13, 14, 15]).
    internal static int BspecSkill(ReadOnlySpan<byte> table)
    {
        if (table.Length < 0x180) return 0;
        long total = 0, denom = 0;
        for (var i = 0; i < 8; i++)
        {
            var end = i < 3 ? i + 5 : 8;
            var start = i < 5 ? 0 : i - 4;
            var weight = 8 + i;
            for (var j = start; j < end; j++)
            {
                var idx = i * 8 + j;
                var a = Math.Min((uint)U16(table, idx * 2), 1024u);
                var b = Math.Min((uint)U16(table, (idx + 64) * 2), 1024u);
                var c = Math.Min(Math.Min((uint)U16(table, (idx + 128) * 2), 256u) * 4u, 1024u);
                total += (a + b + c) * weight;
                denom += 3L * (weight << 10);
            }
        }
        var score = denom > 0 ? (int)(total * 10000 / denom) : 0;
        var extra1 = U16(table, 120 * 2) * 10000 / 59160;
        var extra2 = U16(table, 184 * 2) * 10000 / 59160;
        var result = (score * 70 + extra1 * 20 + extra2 * 10) / 100;
        return Math.Min(result, 10000);
    }
}
