// The photo side of the Spec II converter (SpecIIPhotos.cs) on a card made here: no picture or film of a game's.
// SpecIIPhotosTests.Test(an empty folder's path) says how many checks failed.
using System.Buffers.Binary;
using System.Text;
using GT4Launcher;

static class SpecIIPhotosTests
{
    static int _bad;

    static void Same<T>(T want, T got, string what)
    {
        if (EqualityComparer<T>.Default.Equals(want, got)) return;
        _bad++;
        Console.WriteLine($"photos, {what}: want {want}, got {got}");
    }

    const string Driver = "NOTADRIVERSNAME";

    public static int Test(string dir)
    {
        _bad = 0;

        // a film big enough for the draw rules to differ: its first word moves on until the shuffle is the same under all
        var big = new byte[0x4000 - 8];
        for (var i = 0; i < big.Length; i++) big[i] = (byte)(i * 13 + i / 251);
        var moved = 0;
        for (uint nonce = 1000; nonce <= 4000; nonce += 1000)
        {
            var read = SpecIIPhotos.Decrypt(SpecIIPhotos.Encrypt(big, nonce, SpecIIPhotos.Cipher.Film, false), SpecIIPhotos.Cipher.Film, false);
            Same(true, read is { } x && x.Plain.AsSpan().SequenceEqual(big), "a big film reads back");
            if (read?.Nonce != nonce) moved++;
        }
        Same(true, moved > 0, "its first word was chosen");
        var card = Path.Combine(dir, "specii");
        Directory.CreateDirectory(card);

        // a photo whose size makes the two roundings of the cipher differ, as the PS2 writes it
        var jpeg = new byte[5504 - 8];
        for (var i = 0; i < jpeg.Length; i++) jpeg[i] = (byte)(i * 7);
        jpeg[0] = 0xFF;
        jpeg[1] = 0xD8;
        var thumb = Thumbnail(429, 179, "altezza");
        var photo = SpecIIPhotos.Encrypt(jpeg, 0x12345678, SpecIIPhotos.Cipher.Photo, true, SpecIIPhotos.Rounding.TowardsZero);
        Same(false, photo.AsSpan().SequenceEqual(SpecIIPhotos.Encrypt(jpeg, 0x12345678, SpecIIPhotos.Cipher.Photo, true)), "the roundings differ");
        Folder(card, "PAAAAAAA", photo, thumb);

        // films: an Altezza in Spec II's paint 0, a disc car in an added paint, an imported car and wheels
        var film = Film("ss_louisburg", ["altezza_rs200_98", "supra_rz_97", "_206_wrc_99"], [0, 6, 1], "pdit0001");
        Folder(card, "FBBBBBBB", SpecIIPhotos.Encrypt(film.Bytes, 7, SpecIIPhotos.Cipher.Film, true), thumb);
        // a film on a course Z-tune hasn't
        var lost = Film("tt_suzuka", ["_500_r_72"], [4], "default");
        Folder(card, "FCCCCCCC", SpecIIPhotos.Encrypt(lost.Bytes, 8, SpecIIPhotos.Cipher.Film, true), thumb);

        var list = new byte[0xCC0];
        BinaryPrimitives.WriteUInt32LittleEndian(list.AsSpan(0xC80), 1);
        "PAAAAAAP"u8.CopyTo(list);
        Put(card, "LSTSLIDE", "BASCUS-97436LSTSLIDE", list);
        Put(card, "LSTSLIDE", "icon.sys", IconSys("Slideshow"));

        foreach (var name in new[] { "RDDDDDDD", "REEEEEEE", "BFFFFFFF", "DGGGGGGG", "LSTRPLAY", "GAMEDATA" })
            Put(card, name, "BASCUS-97436" + name, new byte[64]);
        Directory.CreateDirectory(Path.Combine(card, "BASCUS-97328PZZZZZZZ"));
        var before = Snapshot(card);

        var r = SpecIIPhotos.Convert(card);
        Same(1, r.Photos, "photos");
        Same(1, r.Films, "films");
        Same(2, r.Replays, "replays");
        Same(1, r.Ghosts, "ghosts");
        Same(1, r.DemoReplays, "demo replays");
        Same(1, r.ReplayLists, "replay lists");
        Same("BASCUS-97328FBBBBBBB/BASCUS-97328FBBBBBBB BASCUS-97328FBBBBBBB/thumbnail BASCUS-97328FBBBBBBB/icon.sys BASCUS-97328FBBBBBBB/icon0.ico " +
             "BASCUS-97328LSTSLIDE/BASCUS-97328LSTSLIDE BASCUS-97328LSTSLIDE/icon.sys " +
             "BASCUS-97328PAAAAAAA/BASCUS-97328PAAAAAAA BASCUS-97328PAAAAAAA/thumbnail BASCUS-97328PAAAAAAA/icon.sys BASCUS-97328PAAAAAAA/icon0.ico",
            string.Join(' ', r.Files.Select(f => f.Path)), "files");
        Same("film-course film-needs-disc film-paint-needs-disc", Codes(r), "report");
        Same(false, r.Report.Any(n => n.Text.Contains(Driver)), "no name from a film in the report");
        var needs = r.Report.Single(n => n.Code == "film-needs-disc");
        Same("do 1 Peugeot 206 Rally Car '99", $"{needs.Kind} {needs.Count} {string.Join('|', needs.Items)}", "the film's car that needs the disc");

        // the photo's body as it was, under GT4's cipher and rounding
        var made = File(r, "BASCUS-97328PAAAAAAA/BASCUS-97328PAAAAAAA");
        Same(true, made.AsSpan().SequenceEqual(SpecIIPhotos.Encrypt(jpeg, 0x12345678, SpecIIPhotos.Cipher.Photo, false)), "photo data");

        var small = SpecIIPhotos.Decrypt(File(r, "BASCUS-97328PAAAAAAA/thumbnail"), SpecIIPhotos.Cipher.Thumbnail, false);
        Same(true, small != null, "thumbnail opens as GT4's");
        if (small is { } s)
        {
            Same(0x45FE2DD7u, BinaryPrimitives.ReadUInt32LittleEndian(s.Plain), "hidden car's key");
            Same(99u, BinaryPrimitives.ReadUInt32LittleEndian(s.Plain.AsSpan(8)), "course");
            Same(false, s.Plain.AsSpan(0xE8).ContainsAnyExcept((byte)0), "the beta's bytes are gone");
        }

        var icon = File(r, "BASCUS-97328PAAAAAAA/icon.sys");
        Same(28, (int)BinaryPrimitives.ReadUInt16LittleEndian(icon.AsSpan(6)), "line break");
        Same("ＧＲＡＮ　ＴＵＲＩＳＭＯ　４Photo", SjisTitle(icon), "title");

        var scene = SpecIIPhotos.Decrypt(File(r, "BASCUS-97328FBBBBBBB/BASCUS-97328FBBBBBBB"), SpecIIPhotos.Cipher.Film, false);
        Same(true, scene != null, "film opens as GT4's");
        if (scene is { } f)
        {
            var want = (byte[])film.Bytes.Clone();
            want[film.Paint[0]] = 4;  // the Altezza's Super White II
            Same(true, f.Plain.AsSpan().SequenceEqual(want), "film body: only the Altezza's paint number changes");
        }
        Same(true, File(r, "BASCUS-97328LSTSLIDE/BASCUS-97328LSTSLIDE").AsSpan().SequenceEqual(list), "slide show list");
        Same(before, Snapshot(card), "the source is only read");

        // what the target card has is left alone
        var target = Path.Combine(dir, "gt4");
        Directory.CreateDirectory(Path.Combine(target, "BASCUS-97328PAAAAAAA"));
        Directory.CreateDirectory(Path.Combine(target, "BASCUS-97328LSTSLIDE"));
        r = SpecIIPhotos.Convert(card, target);
        Same(0, r.Photos, "photo the card has");
        Same(4, r.Files.Count, "files beside it");
        Same(true, Codes(r).Contains("photo-exists") && Codes(r).Contains("slide-exists"), "report of what is there");

        Damaged(dir, thumb, film.Bytes);

        r = SpecIIPhotos.Convert(Path.Combine(dir, "none"));
        Same(0, r.Files.Count + r.Report.Count + r.Replays, "no folder");
        var empty = Path.Combine(dir, "empty");
        Directory.CreateDirectory(empty);
        r = SpecIIPhotos.Convert(empty, Path.Combine(dir, "none"));
        Same(0, r.Files.Count + r.Report.Count + r.Ghosts, "empty card");
        return _bad;
    }

    // every one of these is left behind and counted, whatever is wrong with it
    static void Damaged(string dir, byte[] thumb, byte[] film)
    {
        var card = Path.Combine(dir, "damaged");
        var jpeg = new byte[0x80 - 8];
        jpeg[0] = 0xFF;
        jpeg[1] = 0xD8;
        var photo = SpecIIPhotos.Encrypt(jpeg, 1, SpecIIPhotos.Cipher.Photo, true);
        byte[] Flip(byte[] b)
        {
            var c = (byte[])b.Clone();
            c[c.Length / 2] ^= 1;
            return c;
        }
        byte[] Sealed(byte[] plain) => SpecIIPhotos.Encrypt(plain, 2, SpecIIPhotos.Cipher.Film, true);
        byte[] Change(Action<byte[]> edit)
        {
            var c = (byte[])film.Clone();
            edit(c);
            return Sealed(c);
        }
        var rhdr = film.AsSpan().IndexOf("RHDR"u8);

        var cases = new List<(byte[]? Data, byte[]? Thumb)>
        {
            (photo.AsSpan(0, 0x7F).ToArray(), thumb), (photo.AsSpan(0, 0x40).ToArray(), thumb), ([], thumb), (Flip(photo), thumb),
            (null, thumb), (photo, null), (photo, Flip(thumb)), (photo, new byte[0x40]), (photo, []),
            (SpecIIPhotos.Encrypt(new byte[0x78], 3, SpecIIPhotos.Cipher.Photo, true), thumb),   // not a picture
        };
        var films = new List<byte[]>
        {
            Sealed(new byte[film.Length]),                                                      // no "PMDI"
            Change(p => p[rhdr] = (byte)'X'),                                                   // no scene
            Change(p => BinaryPrimitives.WriteUInt32LittleEndian(p.AsSpan(rhdr + 4), 0xFFFFFFF0)),
            Change(p => BinaryPrimitives.WriteUInt32LittleEndian(p.AsSpan(rhdr + 4), 12)),        // ends inside the course
            Change(p => BinaryPrimitives.WriteUInt32LittleEndian(p.AsSpan(4), 0)),
            Change(p => p.AsSpan(rhdr + 9).Fill(0x41)),                                          // no end to a label
        };
        var n = 0;
        void Make(char kind, byte[]? data, byte[]? small)
        {
            var name = $"{kind}{n++:0000000}";
            Directory.CreateDirectory(Path.Combine(card, "BASCUS-97436" + name));
            if (data != null) Put(card, name, "BASCUS-97436" + name, data);
            if (small != null) Put(card, name, "thumbnail", small);
        }
        foreach (var (data, small) in cases) Make('P', data, small);
        foreach (var data in films) Make('F', data, thumb);
        var bad = new byte[0xCC0];
        BinaryPrimitives.WriteUInt32LittleEndian(bad.AsSpan(0xC80), 401);
        Put(card, "LSTSLIDE", "BASCUS-97436LSTSLIDE", bad);

        var r = SpecIIPhotos.Convert(card);
        Same(0, r.Files.Count, "nothing from damaged folders");
        Same("photo-damaged", Codes(r), "their report");
        Same(cases.Count + films.Count + 1, r.Report.Sum(x => x.Count), "their count");

        // no size a film can be cut to gets through
        var good = Sealed(film);
        var cut = Path.Combine(dir, "cut");
        for (var size = 0; size < good.Length; size += 0x40)
        {
            Put(cut, $"F{size:0000000}", $"BASCUS-97436F{size:0000000}", good.AsSpan(0, size).ToArray());
            Put(cut, $"F{size:0000000}", "thumbnail", thumb);
        }
        Same(0, SpecIIPhotos.Convert(cut).Files.Count, "cut films");
    }

    static string Codes(SpecIIPhotos.Result r) => string.Join(' ', r.Report.Select(n => n.Code).Order(StringComparer.Ordinal));

    static byte[] File(SpecIIPhotos.Result r, string path) => r.Files.FirstOrDefault(f => f.Path == path)?.Bytes ?? new byte[964];

    static string Snapshot(string dir) => string.Join(';', Directory.GetFiles(dir, "*", SearchOption.AllDirectories).Order(StringComparer.Ordinal)
        .Select(p => p + ":" + SpecIISave.Crc32(System.IO.File.ReadAllBytes(p))));

    static void Put(string card, string code, string file, byte[] bytes)
    {
        var dir = Path.Combine(card, "BASCUS-97436" + code);
        Directory.CreateDirectory(dir);
        System.IO.File.WriteAllBytes(Path.Combine(dir, file), bytes);
    }

    static void Folder(string card, string code, byte[] data, byte[] thumb)
    {
        Put(card, code, "BASCUS-97436" + code, data);
        Put(card, code, "thumbnail", thumb);
        Put(card, code, "icon.sys", IconSys("Photo"));
        Put(card, code, "icon0.ico", [1, 2, 3]);
    }

    static byte[] Thumbnail(uint car, uint course, string text)
    {
        var p = new byte[0xF8];
        BinaryPrimitives.WriteUInt32LittleEndian(p, car);
        BinaryPrimitives.WriteUInt32LittleEndian(p.AsSpan(8), course);
        BinaryPrimitives.WriteUInt32LittleEndian(p.AsSpan(12), 0x22);
        Encoding.ASCII.GetBytes(text).CopyTo(p, 0x90);
        p.AsSpan(0xE8).Fill(0xAB);
        return SpecIIPhotos.Encrypt(p, 9, SpecIIPhotos.Cipher.Thumbnail, true);
    }

    static byte[] IconSys(string second)
    {
        var d = new byte[964];
        "PS2D"u8.CopyTo(d);
        BinaryPrimitives.WriteUInt16LittleEndian(d.AsSpan(6), 4);
        "abcd"u8.CopyTo(d.AsSpan(0xC0));
        Encoding.ASCII.GetBytes(second).CopyTo(d, 0xC4);
        return d;
    }

    // the title's first 28 bytes are "GRAN TURISMO 4" in full width (Shift-JIS); then the second line
    static string SjisTitle(byte[] icon) =>
        Convert.ToHexString(icon, 0xC0, 28) == "826682718260826D814082738274827182688272826C826E81408253"
            ? "ＧＲＡＮ　ＴＵＲＩＳＭＯ　４" + Encoding.ASCII.GetString(icon, 0xC0 + 28, 8).TrimEnd('\0')
            : Convert.ToHexString(icon, 0xC0, 28);

    // cars' labels and paint numbers in a film's chunks; Paint says where each number is
    static (byte[] Bytes, List<int> Paint) Film(string course, string[] cars, byte[] paints, string wheel)
    {
        var p = new List<byte>();
        var paint = new List<int>();
        void Text(string s)
        {
            p.AddRange(Encoding.ASCII.GetBytes(s));
            p.Add(0);
        }
        int Open(string tag)
        {
            var at = p.Count;
            p.AddRange(Encoding.ASCII.GetBytes(tag));
            p.AddRange(new byte[4]);
            return at;
        }
        void Close(int at)
        {
            var size = BitConverter.GetBytes(p.Count - at);
            for (var i = 0; i < 4; i++) p[at + 4 + i] = size[i];
        }
        var c = Open("PMDI");
        p.Add(0);
        Close(c);
        c = Open("FILM");
        p.Add(3);
        Text(Driver);
        Close(c);
        c = Open("RHDR");
        p.Add(2);
        Text(course);
        Text("preview_entry_1");
        p.Add((byte)cars.Length);
        for (var i = 0; i < cars.Length; i++)
        {
            Text(cars[i]);
            Text("colour_label");
            paint.Add(p.Count);
            p.Add(paints[i]);
        }
        p.AddRange(BitConverter.GetBytes(2));
        foreach (var _ in cars)
        {
            var d = Open("CDTL");
            p.Add(2);
            Text("pdi_0008");
            Text("pdi_0008");
            Text(wheel);
            Text("default");
            p.Add(2);
            Close(d);
        }
        Close(c);
        // to a multiple of 0x40 with the two cipher words
        while ((p.Count + 8) % 0x40 != 0) p.Add(0);
        return (p.ToArray(), paint);
    }
}
