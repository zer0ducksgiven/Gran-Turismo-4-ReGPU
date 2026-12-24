using System.IO.Compression;
using System.Text;

namespace GT4Launcher;

/// <summary>
/// GT4's own menu sounds, read from the user's disc image: "cursor", "ok", "cancel" and "disable", which the launcher's
/// pages make as the game's menus do. Nothing is shipped: the sounds come out of the disc the user picked. The menus'
/// songs are in MenuMusic.cs, which reads the disc through here.
///
/// The chain, all on the disc:
/// - ISO 9660 root: GT4.VOL.
/// - GT4.VOL is a RoFS volume (the Gran Turismo Modding Hub's "PS2 GT4 Volume"): a fake GT3 TOC first, the real
///   one at page 0x2159 (0x800 bytes a page). Its header: magic ~"RoFS" (0xACB990AD), page offsets at 0x40 (each
///   XORed with i * 0x14AC327A + 0x14AC327A, one more than the TOC page count at 0x12). Each TOC page is raw deflate,
///   then every byte XOR 0x55. Entry pages (short 0 at +0 = 0) hold keys {parent node id, big endian; name; NUL;
///   padding to 4} followed by the node: type 0 directory {node id}, 1 file {page, time, size}. File data starts
///   after the header's page count (+0x0C) of pages, at page * 0x800.
/// - /sound/gt4se.inf ("GTSE"): the system sound names, each {name offset, u8, index, u8, bank}; bank 0 is
///   /sound/gt4sys.ins (the game loads them in that order, func_00463000).
/// - /sound/gt4sys.ins: "INST", 0x500 byte header ("SShd"), then SPU ADPCM. Sound n's track is at 0x122 +
///   u16[0x124 + 2n]'s second u16; its first event is a0 (key on) with the note. Note 0x20 + k's sample is
///   record k at 0x3AE (16 bytes a record): level at +2, the key that plays it at 44100 Hz at +8, that key's sixteenths of
///   a semitone at +9, sample offset / 8 at +12.
/// </summary>
public static class DiscSound
{
    const uint RofsMagic = 0xACB990AD;
    const int TocPage = 0x2159, PageSize = 0x800;
    const uint OffsetKey = 0x14AC327A;

    static readonly object Lock = new();
    static (string Key, Dictionary<string, byte[]> Wavs)? _cache;
    static readonly string[] Names = ["cursor", "ok", "cancel", "disable"];

    /// <summary>The menus' sounds as WAV files, from the picked disc image or else a GT4 image found in the install
    /// (Find); throws with the reason when there is none. Cached per image.</summary>
    public static Dictionary<string, byte[]> All(string picked)
    {
        var disc = Image(picked);
        var key = disc + "|" + File.GetLastWriteTimeUtc(disc).Ticks;
        lock (Lock)
        {
            if (_cache is { } c && c.Key == key) return c.Wavs;
            var files = Files(disc, "sound", ["gt4se.inf", "gt4sys.ins"]);
            var wavs = Names.ToDictionary(n => n, n => Synth(files[0], files[1], n));
            _cache = (key, wavs);
            return wavs;
        }
    }

    /// <summary>The image the sounds and songs are read from: the picked one, else one found in the install.</summary>
    public static string Image(string picked)
    {
        var chd = File.Exists(picked) && IsChdFile(picked);
        return File.Exists(picked) && !chd ? picked : Find()
            ?? throw new InvalidOperationException(chd ? "The menu sounds are read from an .iso of the disc; yours is a .chd."
                                                       : "Pick your Gran Turismo 4 disc image to hear its menu sounds.");
    }

    /// <summary>Files of GT4.VOL on a disc image: a path of folders ("music/us") and the names in it.</summary>
    public static byte[][] Files(string disc, string folder, string[] names)
    {
        using var iso = new FileStream(disc, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
        var fs = new Volume(iso, FindIsoFile(iso, "GT4.VOL") ?? throw new InvalidDataException("No GT4.VOL on this disc."));
        uint dir = 1;
        foreach (var part in folder.Split('/')) dir = fs.Directory(dir, part);
        return [.. names.Select(n => fs.File(dir, n))];
    }

    /// <summary>A disc image's own name (SCUS_973.28) and version (1.01), from its SYSTEM.CNF; null: it can't be read here (a .chd), or isn't a PS2 disc.</summary>
    public static (string Serial, string Version)? Identify(string disc)
    {
        try
        {
            using var f = new FileStream(disc, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
            if (f.Length < 1 << 20 || FindIsoFile(f, "SYSTEM.CNF") is not { } at) return null;
            var text = Encoding.ASCII.GetString(ReadAt(f, at, 512));
            var boot = System.Text.RegularExpressions.Regex.Match(text, @"BOOT2\s*=\s*cdrom0:\\([A-Z]{4}_\d{3}\.\d{2})");
            return boot.Success ? (boot.Groups[1].Value, System.Text.RegularExpressions.Regex.Match(text, @"VER\s*=\s*([\d.]+)").Groups[1].Value) : null;
        }
        catch (Exception x) when (x is IOException or UnauthorizedAccessException or InvalidDataException or ArgumentException) { return null; }
    }

    static bool IsChdFile(string path)
    {
        try { using var f = File.OpenRead(path); return Game.IsChd(f); }
        catch (Exception x) when (x is IOException or UnauthorizedAccessException) { return false; }
    }

    /// <summary>A GT4 disc image (.iso with GT4.VOL) in the install folder or gt4pc.exe's, when none is picked.</summary>
    static string? Find()
    {
        foreach (var dir in new[] { Paths.Root, Paths.GameDir }.Distinct(StringComparer.OrdinalIgnoreCase))
        {
            if (!System.IO.Directory.Exists(dir)) continue;
            foreach (var iso in System.IO.Directory.EnumerateFiles(dir, "*.iso"))
            {
                if (!Game.IsDiscImage(iso)) continue;
                try
                {
                    using var f = new FileStream(iso, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
                    if (FindIsoFile(f, "GT4.VOL") is not null) return iso;
                }
                catch (Exception x) when (x is IOException or UnauthorizedAccessException or InvalidDataException) { }
            }
        }
        return null;
    }

    // ---- ISO 9660: a file in the root directory, its byte offset

    static long? FindIsoFile(Stream iso, string name)
    {
        var pvd = ReadAt(iso, 16L * 2048, 2048);
        if (pvd[0] != 1 || Encoding.ASCII.GetString(pvd, 1, 5) != "CD001") throw new InvalidDataException("Not a disc image.");
        uint lba = BitConverter.ToUInt32(pvd, 156 + 2), size = BitConverter.ToUInt32(pvd, 156 + 10);
        var dir = ReadAt(iso, lba * 2048L, (int)Math.Min(size, 1 << 20));
        for (int i = 0; i < dir.Length;)
        {
            int len = dir[i];
            if (len == 0) { i = (i / 2048 + 1) * 2048; continue; } // records don't cross sectors
            int nl = dir[i + 32];
            var n = Encoding.ASCII.GetString(dir, i + 33, nl).Split(';')[0];
            if (string.Equals(n, name, StringComparison.OrdinalIgnoreCase)) return BitConverter.ToUInt32(dir, i + 2) * 2048L;
            i += len;
        }
        return null;
    }

    static byte[] ReadAt(Stream s, long at, int n)
    {
        var b = new byte[n];
        s.Position = at;
        s.ReadExactly(b);
        return b;
    }

    // ---- GT4.VOL (RoFS)

    sealed class Volume
    {
        readonly Stream _iso;
        readonly long _data;
        readonly List<byte[]> _pages = [];

        public Volume(Stream iso, long vol)
        {
            _iso = iso;
            long toc = vol + (long)TocPage * PageSize;
            var head = ReadAt(iso, toc, 0x40);
            if (BitConverter.ToUInt32(head, 0) != RofsMagic) throw new InvalidDataException("GT4.VOL isn't the retail volume this reads.");
            int pageCount = BitConverter.ToInt32(head, 0x0C), tocPages = BitConverter.ToUInt16(head, 0x12);
            _data = toc + (long)pageCount * PageSize;
            var table = ReadAt(iso, toc + 0x40, (tocPages + 1) * 4);
            var offs = new uint[tocPages + 1];
            for (int i = 0; i <= tocPages; i++) offs[i] = BitConverter.ToUInt32(table, i * 4) ^ unchecked((uint)i * OffsetKey + OffsetKey);
            for (int i = 0; i < tocPages; i++)
            {
                var packed = ReadAt(iso, toc + offs[i], (int)(offs[i + 1] - offs[i]));
                using var inflate = new DeflateStream(new MemoryStream(packed), CompressionMode.Decompress);
                using var page = new MemoryStream();
                inflate.CopyTo(page);
                var p = page.ToArray();
                for (int j = 0; j < p.Length; j++) p[j] ^= 0x55;
                _pages.Add(p);
            }
        }

        // the node after a key {parent, big endian; name; NUL} in an entry page
        (byte[] Page, int At) Find(uint parent, string name)
        {
            var key = new byte[4 + name.Length + 1];
            key[0] = (byte)(parent >> 24); key[1] = (byte)(parent >> 16); key[2] = (byte)(parent >> 8); key[3] = (byte)parent;
            Encoding.ASCII.GetBytes(name, 0, name.Length, key, 4);
            foreach (var p in _pages)
            {
                if (BitConverter.ToInt16(p, 0) != 0) continue; // an index page: names cut short, no nodes
                int at = p.AsSpan().IndexOf(key);
                if (at >= 0) return (p, at + ((key.Length + 3) & ~3));
            }
            throw new InvalidDataException($"No {name} in GT4.VOL.");
        }

        public uint Directory(uint parent, string name)
        {
            var (p, at) = Find(parent, name);
            if (p[at] != 0) throw new InvalidDataException($"{name} in GT4.VOL isn't a folder.");
            return BitConverter.ToUInt32(p, at + 1);
        }

        public byte[] File(uint parent, string name)
        {
            var (p, at) = Find(parent, name);
            if (p[at] != 1) throw new InvalidDataException($"{name} in GT4.VOL is stored in a way this doesn't read.");
            int page = BitConverter.ToInt32(p, at + 1), size = BitConverter.ToInt32(p, at + 9);
            if (size <= 0 || size > 16 << 20) throw new InvalidDataException($"{name} in GT4.VOL has a bad size.");
            return ReadAt(_iso, _data + (long)page * PageSize, size);
        }
    }

    // ---- the sound: gt4se.inf's name to gt4sys.ins's sample, decoded to a WAV at the game's pitch and level

    static byte[] Synth(byte[] inf, byte[] ins, string name)
    {
        if (Encoding.ASCII.GetString(inf, 0, 4) != "GTSE") throw new InvalidDataException("gt4se.inf isn't a sound list.");
        if (Encoding.ASCII.GetString(ins, 0, 4) != "INST" || Encoding.ASCII.GetString(ins, 0x2C, 4) != "SShd")
            throw new InvalidDataException("gt4sys.ins isn't a sound bank.");
        int count = BitConverter.ToInt32(inf, 12), sound = -1;
        for (int i = 0; i < count && sound < 0; i++)
        {
            int at = 16 + i * 8, off = BitConverter.ToInt32(inf, at), end = Array.IndexOf(inf, (byte)0, off);
            if (end > off && Encoding.ASCII.GetString(inf, off, end - off) == name && inf[at + 7] == 0) sound = inf[at + 5];
        }
        if (sound < 0) throw new InvalidDataException($"No {name} sound on the disc.");

        const int tracks = 0x122, records = 0x3AE, body = 0x500;
        int entry = tracks + BitConverter.ToUInt16(ins, tracks + 2 + 2 * sound);
        int track = tracks + BitConverter.ToUInt16(ins, entry + 2);
        if (ins[track] != 0xA0) throw new InvalidDataException("The sound's track doesn't start with a note.");
        int note = ins[track + 1], k = note - 0x20;
        if (k < 0 || records + 16 * k + 14 > body) throw new InvalidDataException("The sound's note has no sample.");
        int sample = body + BitConverter.ToUInt16(ins, records + 16 * k + 12) * 8;
        var pcm = DecodeAdpcm(ins, sample);
        // The level as the game plays "ok" in its menus (gt4pc's GT4_SPU_LOG): voice volume 0x130F, about 30% of full
        // scale, for a record of level 0x6E.
        double volume = 0x130F * 2 / 32768.0 * ins[records + 16 * k + 2] / 0x6E;
        double rate = 44100 * Math.Pow(2, (note - ins[records + 16 * k + 8] + (sbyte)ins[records + 16 * k + 9] / 16.0) / 12);
        for (int i = 0; i < pcm.Length; i++) pcm[i] = (short)Math.Clamp(pcm[i] * volume, short.MinValue, short.MaxValue);
        return Wav(pcm, (int)Math.Round(rate));
    }

    static readonly int[,] Filter = { { 0, 0 }, { 60, 0 }, { 115, -52 }, { 98, -55 }, { 122, -60 } };

    // PS2 SPU ADPCM: 16 byte blocks of 28 samples, up to the block with the end flag
    public static short[] DecodeAdpcm(byte[] d, int at)
    {
        var o = new List<short>();
        int h1 = 0, h2 = 0;
        for (int b = at; b + 16 <= d.Length; b += 16)
        {
            int shift = d[b] & 15, f = Math.Min(d[b] >> 4, 4), flags = d[b + 1];
            for (int i = 0; i < 28; i++)
            {
                int n = d[b + 2 + i / 2];
                n = (i & 1) != 0 ? n >> 4 : n & 15;
                if (n >= 8) n -= 16;
                int s = ((n << 12) >> shift) + ((h1 * Filter[f, 0] + h2 * Filter[f, 1] + 32) >> 6);
                s = Math.Clamp(s, short.MinValue, short.MaxValue);
                o.Add((short)s);
                h2 = h1; h1 = s;
            }
            if ((flags & 1) != 0) break;
        }
        return [.. o];
    }

    public static byte[] Wav(short[] pcm, int rate, int channels = 1)
    {
        using var m = new MemoryStream();
        using var w = new BinaryWriter(m);
        w.Write("RIFF"u8); w.Write(36 + pcm.Length * 2); w.Write("WAVE"u8);
        w.Write("fmt "u8); w.Write(16); w.Write((short)1); w.Write((short)channels); w.Write(rate); w.Write(rate * 2 * channels); w.Write((short)(2 * channels)); w.Write((short)16);
        w.Write("data"u8); w.Write(pcm.Length * 2);
        w.Write(System.Runtime.InteropServices.MemoryMarshal.AsBytes(pcm.AsSpan()));
        w.Flush();
        return m.ToArray();
    }
}
