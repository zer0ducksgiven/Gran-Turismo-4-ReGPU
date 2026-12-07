using System.IO.MemoryMappedFiles;

namespace GT4Launcher;

/// <summary>
/// Applies an xdelta3 patch (VCDIFF, RFC 3284, with xdelta3's DJW secondary compression) to a source file: how
/// Spec II is installed (SpecII.MakeDisc). Written from the format, as tools/xdelta_decode.py: the default code
/// table, source copies from the source file and target copies within the window. The target is written in order,
/// so the caller hashes it as it goes. Each window's Adler-32, when the patch has one, is checked.
/// </summary>
public static class VcDiff
{
    /// <summary>patch: read in order. progress(fraction of the patch read). write(window bytes, count).</summary>
    public static void Apply(Stream patch, long patchBytes, string sourceFile, Action<byte[], int> write, Action<double> progress, CancellationToken cancel)
    {
        var r = new Reader(patch);
        if (r.Byte() != 0xD6 || r.Byte() != 0xC3 || r.Byte() != 0xC4 || r.Byte() != 0)
            throw new InvalidDataException("This isn't an xdelta patch.");
        int hdr = r.Byte();
        int secondary = (hdr & 1) != 0 ? r.Byte() : 0;
        if (secondary is not (0 or 1)) throw new InvalidDataException($"The patch uses a compression this launcher can't read (xdelta secondary {secondary}).");
        if ((hdr & 2) != 0) throw new InvalidDataException("The patch uses its own code table, which this launcher can't read.");
        if ((hdr & 4) != 0) r.Skip(r.Int()); // application header: the file names it was made from

        using var map = MemoryMappedFile.CreateFromFile(sourceFile, FileMode.Open, null, 0, MemoryMappedFileAccess.Read);
        using var src = map.CreateViewAccessor(0, 0, MemoryMappedFileAccess.Read);
        long srcLength = new FileInfo(sourceFile).Length;
        var table = CodeTable;
        var near = new long[4];
        var same = new long[768];
        byte[] target = [];

        while (!r.End)
        {
            cancel.ThrowIfCancellationRequested();
            int wi = r.Byte();
            long sl = 0, sp = 0;
            if ((wi & 3) != 0)
            {
                if ((wi & 2) != 0) throw new InvalidDataException("The patch copies from its own output, which this launcher can't do.");
                sl = r.Int(); sp = r.Int();
                if (sp < 0 || sp + sl > srcLength) throw new InvalidDataException("The patch reads past the end of the disc image: it's for another image.");
            }
            r.Int(); // the delta's length
            int tl = checked((int)r.Int());
            int di = r.Byte();
            int dlen = checked((int)r.Int()), ilen = checked((int)r.Int()), alen = checked((int)r.Int());
            uint? adler = (wi & 4) != 0 ? (uint)(r.Byte() << 24 | r.Byte() << 16 | r.Byte() << 8 | r.Byte()) : null;
            var data = r.Bytes(dlen);
            var inst = r.Bytes(ilen);
            var addr = r.Bytes(alen);
            if ((di & 7) != 0 && secondary != 1) throw new InvalidDataException("The patch is damaged (secondary compression without a compressor).");
            if ((di & 1) != 0) data = Djw.Decode(data);
            if ((di & 2) != 0) inst = Djw.Decode(inst);
            if ((di & 4) != 0) addr = Djw.Decode(addr);

            if (target.Length < tl) target = new byte[tl];
            Array.Clear(near); Array.Clear(same);
            int nextNear = 0, dp = 0, ip = 0, ap = 0, t = 0;
            while (ip < inst.Length)
            {
                int code = inst[ip++];
                for (int half = 0; half < 2; half++)
                {
                    var (kind, size0, mode) = table[code, half];
                    if (kind == 0) continue;
                    long size = size0 != 0 ? size0 : Int(inst, ref ip);
                    if (size > tl - t) throw new InvalidDataException("The patch is damaged (an instruction runs past its window).");
                    int s = (int)size;
                    switch (kind)
                    {
                        case 1: // ADD
                            Buffer.BlockCopy(data, dp, target, t, s);
                            dp += s;
                            break;
                        case 2: // RUN
                            target.AsSpan(t, s).Fill(data[dp++]);
                            break;
                        default: // COPY
                            {
                                long here = sl + t, a;
                                if (mode == 0) a = Int(addr, ref ap);
                                else if (mode == 1) a = here - Int(addr, ref ap);
                                else if (mode < 6) a = near[mode - 2] + Int(addr, ref ap);
                                else a = same[(mode - 6) * 256 + addr[ap++]];
                                near[nextNear] = a; nextNear = (nextNear + 1) & 3;
                                same[a % 768] = a;
                                if (a < 0 || a >= here) throw new InvalidDataException("The patch is damaged (a copy from outside its window).");
                                int done = 0;
                                if (a < sl) // from the source, up to the end of its segment
                                {
                                    int n = (int)Math.Min(s, sl - a);
                                    src.ReadArray(sp + a, target, t, n);
                                    done = n;
                                }
                                // the rest from this window's own output: byte by byte, it may overlap what it writes
                                for (int from = (int)(a + done - sl), to = t + done; done < s; done++) target[to++] = target[from++];
                                break;
                            }
                    }
                    t += s;
                }
            }
            if (t != tl || dp != data.Length || ap != addr.Length) throw new InvalidDataException("The patch is damaged (a window doesn't add up).");
            if (adler is uint want && Adler32(target, tl) != want)
                throw new InvalidDataException("The result doesn't match the patch's checksum: the beta disc image isn't the one it was made from.");
            write(target, tl);
            progress(patchBytes > 0 ? Math.Min(1, (double)r.Position / patchBytes) : 0);
        }
    }

    static long Int(byte[] b, ref int p)
    {
        long v = 0;
        while (true)
        {
            if (p >= b.Length) throw new InvalidDataException("The patch is damaged (a number runs past its section).");
            int c = b[p++];
            v = v << 7 | (uint)(c & 0x7F);
            if ((c & 0x80) == 0) return v;
        }
    }

    static uint Adler32(byte[] b, int n)
    {
        uint a = 1, s = 0;
        for (int i = 0; i < n;)
        {
            int end = Math.Min(n, i + 5552);
            for (; i < end; i++) { a += b[i]; s += a; }
            a %= 65521; s %= 65521;
        }
        return s << 16 | a;
    }

    // RFC 3284's default code table: (kind 0 none, 1 ADD, 2 RUN, 3 COPY; size, 0 = in the instruction stream; mode)
    static readonly (int Kind, int Size, int Mode)[,] CodeTable = MakeTable();

    static (int, int, int)[,] MakeTable()
    {
        var t = new (int, int, int)[256, 2];
        int i = 0;
        t[i++, 0] = (2, 0, 0);
        t[i++, 0] = (1, 0, 0);
        for (int s = 1; s <= 17; s++) t[i++, 0] = (1, s, 0);
        for (int m = 0; m < 9; m++)
        {
            t[i++, 0] = (3, 0, m);
            for (int s = 4; s <= 18; s++) t[i++, 0] = (3, s, m);
        }
        for (int m = 0; m < 9; m++)
            for (int a = 1; a <= 4; a++)
                for (int c = 4; c <= (m < 6 ? 6 : 4); c++) { t[i, 0] = (1, a, 0); t[i++, 1] = (3, c, m); }
        for (int m = 0; m < 9; m++) { t[i, 0] = (3, 4, m); t[i++, 1] = (1, 1, 0); }
        if (i != 256) throw new InvalidOperationException("code table");
        return t;
    }

    /// <summary>The patch, read in order (a zip entry's stream can't seek).</summary>
    sealed class Reader(Stream s)
    {
        readonly BufferedStream _s = new(s, 1 << 20);
        int _peek = -1;
        public long Position { get; private set; }
        public bool End
        {
            get
            {
                if (_peek < 0) _peek = _s.ReadByte();
                return _peek < 0;
            }
        }
        public int Byte()
        {
            int b = _peek >= 0 ? _peek : _s.ReadByte();
            _peek = -1;
            if (b < 0) throw new InvalidDataException("The patch ends early: it's damaged or incomplete.");
            Position++;
            return b;
        }
        public long Int()
        {
            long v = 0;
            for (int i = 0; i < 10; i++)
            {
                int c = Byte();
                v = v << 7 | (uint)(c & 0x7F);
                if ((c & 0x80) == 0) return v;
            }
            throw new InvalidDataException("The patch is damaged (a number is too long).");
        }
        public byte[] Bytes(int n)
        {
            var b = new byte[n];
            int at = 0;
            if (n > 0 && _peek >= 0) { b[at++] = (byte)_peek; _peek = -1; }
            while (at < n)
            {
                int got = _s.Read(b, at, n - at);
                if (got <= 0) throw new InvalidDataException("The patch ends early: it's damaged or incomplete.");
                at += got;
            }
            Position += n;
            return b;
        }
        public void Skip(long n) { for (long i = 0; i < n; i++) Byte(); }
    }

    /// <summary>xdelta3's DJW coder: Huffman codes per group of 256 symbols, their lengths themselves MTF and
    /// run-length coded with a 22-symbol code (as tools/xdelta_decode.py).</summary>
    static class Djw
    {
        const int Peek = 12; // bits decoded at once from a table; longer codes go bit by bit

        public static byte[] Decode(byte[] buf)
        {
            int p = 0;
            long size = Int(buf, ref p);
            var b = new Bits(buf, p);
            int groups = b.Read(3) + 1;
            int sector = groups > 1 ? (b.Read(5) + 1) * 5 : (int)Math.Max(1, size);
            int sectors = size == 0 ? 0 : (int)(1 + (size - 1) / sector);
            int nc = b.Read(4) + 7;
            var cl = new int[22];
            for (int i = 0; i < nc; i++) cl[i] = b.Read(4);
            var clTable = new Huffman(cl, 15);
            var mtf = new int[] { 0, 4, 5, 6, 7, 8, 9, 10, 3, 11, 2, 12, 13, 1, 14, 15, 16, 17, 18, 19, 20 };
            var lens = Decode12(b, clTable, mtf, 256 * groups, 256);
            var tables = new Huffman[groups];
            for (int g = 0; g < groups; g++) tables[g] = new Huffman(lens.AsSpan(g * 256, 256).ToArray(), 20);
            int[]? select = null;
            if (groups > 1)
            {
                var sc = new int[groups + 1];
                for (int i = 0; i <= groups; i++) sc[i] = b.Read(3);
                var sm = new int[groups + 1];
                for (int i = 0; i <= groups; i++) sm[i] = i;
                select = Decode12(b, new Huffman(sc, 7), sm, sectors, 0);
            }
            var output = new byte[size];
            long at = 0;
            for (int c = 0; c < sectors; c++)
            {
                var t = tables[select is null ? 0 : select[c]];
                long n = Math.Min(sector, size - at);
                for (long i = 0; i < n; i++) output[at++] = (byte)t.Symbol(b, 256);
            }
            return output;
        }

        static int MoveToFront(int[] m, int i)
        {
            int s = m[i];
            for (int k = i; k > 0; k--) m[k] = m[k - 1];
            m[0] = s;
            return s;
        }

        static int[] Decode12(Bits b, Huffman t, int[] mtf, int count, int skip)
        {
            var v = new int[count];
            int n = 0, rep = 0, mt = 0, shift = 0;
            while (n < count)
            {
                if (skip != 0 && n >= skip && v[n - skip] == 0) { v[n++] = 0; continue; }
                if (rep != 0) { v[n++] = mtf[0]; rep--; continue; }
                if (mt != 0) { v[n++] = MoveToFront(mtf, mt); mt = 0; continue; }
                mt = t.Symbol(b, 22);
                if (mt <= 1) { rep = (mt + 1) << shift; mt = 0; shift++; }
                else { mt--; shift = 0; }
            }
            if (rep != 0) throw new InvalidDataException("The patch is damaged (code lengths).");
            return v;
        }

        /// <summary>Bits, first bit of a byte its lowest; values read high bit first.</summary>
        sealed class Bits(byte[] b, int start)
        {
            readonly byte[] _b = b;
            long _pos = (long)start * 8;

            public int Read(int n)
            {
                int v = 0;
                for (int i = 0; i < n; i++) v = v << 1 | Next();
                return v;
            }
            public int Next()
            {
                long byteAt = _pos >> 3;
                if (byteAt >= _b.Length) throw new InvalidDataException("The patch is damaged (a compressed section ends early).");
                int bit = _b[byteAt] >> (int)(_pos & 7) & 1;
                _pos++;
                return bit;
            }
            /// <summary>The next Peek bits, first in the lowest bit (zeros past the end).</summary>
            public int PeekBits()
            {
                long byteAt = _pos >> 3;
                uint w = 0;
                for (int k = 0; k < 3; k++)
                    if (byteAt + k < _b.Length) w |= (uint)_b[byteAt + k] << (8 * k);
                return (int)(w >> (int)(_pos & 7)) & ((1 << Peek) - 1);
            }
            public void Skip(int n) => _pos += n;
        }

        /// <summary>A canonical code from its lengths (xdelta3's djw_build_decoder).</summary>
        sealed class Huffman
        {
            readonly int[] _inorder, _base, _limit;
            readonly int _min, _max;
            readonly int[] _fast; // Peek bits -> symbol << 5 | length, or -1

            public Huffman(int[] lengths, int absMax)
            {
                var count = new int[absMax + 2];
                foreach (var l in lengths) count[l]++;
                _min = absMax + 1;
                for (int i = 1; i <= absMax; i++) if (count[i] != 0) { _min = i; break; }
                _max = 0;
                for (int i = absMax; i > 0; i--) if (count[i] != 0) { _max = i; break; }
                _base = new int[absMax + 2]; _limit = new int[absMax + 2];
                var first = new int[absMax + 2];
                if (_min <= absMax) _limit[_min] = count[_min] - 1;
                for (int i = _min + 1; i <= _max; i++)
                {
                    int ll = (_limit[i - 1] + 1) << 1;
                    first[i] = first[i - 1] + count[i - 1];
                    _limit[i] = ll + count[i] - 1;
                    _base[i] = ll - first[i];
                }
                _inorder = new int[lengths.Length];
                var next = (int[])first.Clone();
                for (int i = 0; i < lengths.Length; i++)
                    if (lengths[i] != 0) _inorder[next[lengths[i]]++] = i;

                _fast = new int[1 << Peek];
                Array.Fill(_fast, -1);
                for (int l = _min; l <= Math.Min(_max, Peek); l++)
                    for (int code = _limit[l] - count[l] + 1; code <= _limit[l]; code++)
                    {
                        int off = code - _base[l];
                        if (off < 0 || off >= _inorder.Length) continue;
                        int rev = 0;
                        for (int k = 0; k < l; k++) rev |= (code >> (l - 1 - k) & 1) << k;
                        for (int fill = 0; fill < 1 << (Peek - l); fill++) _fast[rev | fill << l] = _inorder[off] << 5 | l;
                    }
            }

            public int Symbol(Bits b, int maxSymbol)
            {
                int f = _fast[b.PeekBits()];
                if (f >= 0 && (f >> 5) <= maxSymbol) { b.Skip(f & 31); return f >> 5; }
                int code = 0, bits = 0;
                while (true)
                {
                    if (bits == _max) throw new InvalidDataException("The patch is damaged (a bad code).");
                    code = code << 1 | b.Next();
                    bits++;
                    if (bits >= _min && code <= _limit[bits]) break;
                }
                int o = code - _base[bits];
                if (o < 0 || o > maxSymbol || o >= _inorder.Length) throw new InvalidDataException("The patch is damaged (a bad code).");
                return _inorder[o];
            }
        }
    }
}
