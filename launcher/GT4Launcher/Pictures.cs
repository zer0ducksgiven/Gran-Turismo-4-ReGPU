using System.Buffers.Binary;
using System.IO.Compression;

namespace GT4Launcher;

/// <summary>A picture in memory, 8 bits of red, green and blue: read from the PNGs the game writes, cut, and written
/// as a PNG. (.NET has no pictures of its own on Linux.)</summary>
public sealed class Picture(int width, int height, byte[] rgb)
{
    public readonly int Width = width, Height = height;
    readonly byte[] _rgb = rgb;

    static readonly byte[] Magic = [0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A];

    /// <summary>A PNG of 8-bit RGB or RGBA, not interlaced (src/host/png.cpp writes such).</summary>
    public static Picture Read(string file)
    {
        var d = File.ReadAllBytes(file);
        if (d.Length < 33 || !d.AsSpan(0, 8).SequenceEqual(Magic)) throw new InvalidDataException("Not a PNG.");
        int w = 0, h = 0, n = 0;
        using var packed = new MemoryStream();
        for (int at = 8; at + 12 <= d.Length;)
        {
            int size = BinaryPrimitives.ReadInt32BigEndian(d.AsSpan(at));
            var kind = System.Text.Encoding.ASCII.GetString(d, at + 4, 4);
            if (size < 0 || at + 12 + size > d.Length) throw new InvalidDataException("The PNG is cut short.");
            if (kind == "IHDR")
            {
                (w, h) = (BinaryPrimitives.ReadInt32BigEndian(d.AsSpan(at + 8)), BinaryPrimitives.ReadInt32BigEndian(d.AsSpan(at + 12)));
                n = d[at + 17] switch { 2 => 3, 6 => 4, _ => 0 };
                if (n == 0 || d[at + 16] != 8 || d[at + 20] != 0 || w is < 1 or > 16384 || h is < 1 or > 16384) throw new InvalidDataException("A PNG of a kind this doesn't read.");
            }
            else if (kind == "IDAT") packed.Write(d, at + 8, size);
            else if (kind == "IEND") break;
            at += 12 + size;
        }
        packed.Position = 0;
        using var z = new ZLibStream(packed, CompressionMode.Decompress);
        var (rgb, row, above) = (new byte[w * h * 3], new byte[w * n], new byte[w * n]);
        for (int y = 0; y < h; y++)
        {
            int filter = z.ReadByte();
            z.ReadExactly(row);
            for (int i = 0; i < row.Length; i++)
            {
                int a = i >= n ? row[i - n] : 0, b = above[i], c = i >= n ? above[i - n] : 0;
                row[i] += filter switch { 0 => 0, 1 => (byte)a, 2 => (byte)b, 3 => (byte)((a + b) / 2), 4 => Paeth(a, b, c), _ => throw new InvalidDataException("A damaged PNG.") };
            }
            for (int x = 0; x < w; x++) row.AsSpan(x * n, 3).CopyTo(rgb.AsSpan((y * w + x) * 3));
            (row, above) = (above, row);
        }
        return new(w, h, rgb);
    }

    static byte Paeth(int a, int b, int c)
    {
        int p = a + b - c, pa = Math.Abs(p - a), pb = Math.Abs(p - b), pc = Math.Abs(p - c);
        return (byte)(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
    }

    public Picture Cut(int x, int y, int w, int h)
    {
        x = Math.Clamp(x, 0, Width - 1); y = Math.Clamp(y, 0, Height - 1);
        w = Math.Clamp(w, 1, Width - x); h = Math.Clamp(h, 1, Height - y);
        var o = new byte[w * h * 3];
        for (int i = 0; i < h; i++) Array.Copy(_rgb, ((y + i) * Width + x) * 3, o, i * w * 3, w * 3);
        return new(w, h, o);
    }

    /// <summary>The picture's mean colour, 0..255.</summary>
    public (double R, double G, double B) Mean
    {
        get
        {
            long r = 0, g = 0, b = 0, n = _rgb.Length / 3;
            for (int i = 0; i < _rgb.Length; i += 3) { r += _rgb[i]; g += _rgb[i + 1]; b += _rgb[i + 2]; }
            return ((double)r / n, (double)g / n, (double)b / n);
        }
    }

    public void Write(string file)
    {
        using var f = new MemoryStream();
        f.Write(Magic);
        var head = new byte[13];
        BinaryPrimitives.WriteInt32BigEndian(head, Width);
        BinaryPrimitives.WriteInt32BigEndian(head.AsSpan(4), Height);
        (head[8], head[9]) = (8, 2);
        Chunk(f, "IHDR", head);
        using var packed = new MemoryStream();
        using (var z = new ZLibStream(packed, CompressionLevel.Optimal, true))
        {
            var row = new byte[Width * 3 + 1];
            row[0] = 2; // each line less the one above it
            for (int y = 0; y < Height; y++)
            {
                for (int i = 0, at = y * Width * 3; i < Width * 3; i++, at++) row[i + 1] = (byte)(_rgb[at] - (y > 0 ? _rgb[at - Width * 3] : 0));
                z.Write(row);
            }
        }
        Chunk(f, "IDAT", packed.ToArray());
        Chunk(f, "IEND", []);
        File.WriteAllBytes(file, f.ToArray());
    }

    static void Chunk(Stream f, string kind, byte[] data)
    {
        var b = new byte[data.Length + 12];
        BinaryPrimitives.WriteInt32BigEndian(b, data.Length);
        System.Text.Encoding.ASCII.GetBytes(kind, b.AsSpan(4));
        data.CopyTo(b, 8);
        uint crc = 0xFFFFFFFF;
        foreach (var x in b.AsSpan(4, data.Length + 4))
        {
            crc ^= x;
            for (int k = 0; k < 8; k++) crc = (crc & 1) != 0 ? crc >> 1 ^ 0xEDB88320 : crc >> 1;
        }
        BinaryPrimitives.WriteUInt32BigEndian(b.AsSpan(data.Length + 8), ~crc);
        f.Write(b);
    }
}
