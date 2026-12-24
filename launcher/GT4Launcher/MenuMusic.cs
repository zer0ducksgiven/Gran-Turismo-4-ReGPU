using System.Runtime.Intrinsics;
using System.Text;

namespace GT4Launcher;

/// <summary>
/// The songs of GT4's own menus, for the launcher's: made from the player's disc image while they play, in memory.
/// Nothing is shipped and nothing is written.
///
/// GT4 keeps them as sequences (/music/us/map.sqt: the World Map's five, 480 ticks a beat, MIDI's events with the time
/// to each before it, a loop between controller 99's 20 and 30) and their instruments as a bank (map.ins: programs of
/// tones, each a PS2 ADPCM sample on a range of keys with the sound chip's envelope). /music/us/mid.inf names the
/// composer. The bank's layout and what the sound driver makes of pan and level are also in src/hal/midi_song.cpp,
/// which writes such files from the player's own MIDI songs. The rest is the PS2's sound chip as the game has it
/// (src/hal/spu2.cpp): its pitches, its envelopes, its reverb (libsd's Studio C) and how it reads between two samples.
/// </summary>
public static class MenuMusic
{
    const int Rate = 48000; // the sound chip's
    /// <summary>A song: the name shown, its file and its number in that file.</summary>
    public sealed record Track(string Name, string File, int Number);
    public static readonly Track[] Tracks = [.. Enumerable.Range(1, 5).Select(i => new Track($"World Map {i}", "map", i - 1))];

    /// <summary>The composer, as the disc says it.</summary>
    public static string Artist(string picked)
    {
        var inf = DiscSound.Files(DiscSound.Image(picked), "music/us", ["mid.inf"])[0];
        var words = Encoding.Latin1.GetString(inf).Split('\0', StringSplitOptions.RemoveEmptyEntries);
        int song = Array.FindIndex(words, w => w.EndsWith(".mid", StringComparison.OrdinalIgnoreCase));
        return song >= 0 && song + 1 < words.Length ? words[song + 1] : "";
    }

    /// <summary>One song as a WAV file: once through, then into its loop again as it fades.</summary>
    public static byte[] Render(string picked, int track)
    {
        var t = Tracks[track];
        var files = DiscSound.Files(DiscSound.Image(picked), "music/us", [t.File + ".sqt", t.File + ".ins"]);
        return DiscSound.Wav(new Player(files[0], files[1], t.Number).Play(), Rate, 2);
    }

    static double Side(int i) => (i < 64 ? 127 : i == 64 ? 120 : i < 80 ? 175 - i : Math.Max(0, 254 - 2 * i)) / 127.0;

    // Pcm: 16 of silence, the samples and, if it loops, some of its loop once more. Turn: a loop's length (0: played once), at End
    // one goes that far back.
    sealed record Sample(float[] Pcm, int End, int Turn);

    sealed record Tone(int Lo, int Hi, double Pitch, int A1, int A2, double Gain, int Pan, double Bend, bool Echo, Sample Wave);

    sealed class Voice(Tone tone, int channel, int key, double left, double right)
    {
        public readonly Tone Tone = tone;
        public readonly int Channel = channel, Key = key;
        public readonly double Left = left, Right = right;
        public int At = Taps, Part, Pitch; // the next sample, the 4096ths on the way to it, and how many of them it goes at a time
        public int Phase, Level, Wait;

        /// <summary>The sound chip's envelope, one of its 48000 steps a second: attack, decay, held, released.</summary>
        public void Step()
        {
            if (--Wait > 0) return;
            int a1 = Tone.A1, a2 = Tone.A2;
            bool falls = Phase is 1 or 3 || (Phase == 2 && (a2 & 0x4000) != 0);
            bool curved = Phase switch { 0 => (a1 & 0x8000) != 0, 1 => true, 2 => (a2 & 0x8000) != 0, _ => (a2 & 0x20) != 0 };
            int shift = Phase switch { 0 => a1 >> 10 & 31, 1 => a1 >> 4 & 15, 2 => a2 >> 8 & 31, _ => a2 & 31 };
            int rate = Phase switch { 0 => a1 >> 8 & 3, 2 => a2 >> 6 & 3, _ => 0 };
            Wait = 1 << Math.Max(0, shift - 11);
            int step = (falls ? rate - 8 : 7 - rate) * (1 << Math.Max(0, 11 - shift));
            if (curved && !falls && Level > 0x6000) Wait *= 4;
            if (curved && falls) step = step * Level >> 15;
            Level = Math.Clamp(Level + step, 0, 32767);
            if (Phase == 0 && Level == 32767) Phase = 1;
            else if (Phase == 1 && Level <= ((a1 & 15) + 1) * 0x800) Phase = 2;
        }
    }

    sealed class Player
    {
        readonly byte[] _seq, _bank;
        readonly int _start, _base, _unit, _samples, _velocities;
        readonly Dictionary<int, Sample> _waves = [];
        readonly Dictionary<int, (bool All, List<Tone> Tones)?> _programs = [];
        readonly List<Voice> _voices = [];
        readonly int[] _program = new int[16], _volume = new int[16], _pan = new int[16], _expression = new int[16];
        readonly int[] _bend = new int[16];

        public Player(byte[] sqt, byte[] ins, int song)
        {
            (_seq, _bank) = (sqt, ins);
            if (Encoding.ASCII.GetString(sqt, 0, 4) != "Ssqt" || Encoding.ASCII.GetString(ins, 0, 4) != "INST") throw new InvalidDataException("The disc's menu music isn't in the form expected.");
            _start = BitConverter.ToInt32(sqt, 8 + 4 * song);
            _base = 0x20 + BitConverter.ToInt32(ins, 0x30);
            _unit = BitConverter.ToInt32(ins, 0x30 + 4 * 27) != 0 ? 8 : 16;
            _samples = BitConverter.ToInt32(ins, 0x14);
            _velocities = BitConverter.ToInt32(ins, 0x34) is > 0 and var v ? 0x20 + v + 2 : 0;
        }

        Sample Wave(int offset)
        {
            if (_waves.TryGetValue(offset, out var have)) return have;
            int at = _samples + offset, loop = 0;
            var pcm = DiscSound.DecodeAdpcm(_bank, at);
            for (int b = 0; b < pcm.Length / 28; b++) if ((_bank[at + 16 * b + 1] & 4) != 0) loop = b * 28;
            bool loops = (_bank[at + 16 * (pcm.Length / 28 - 1) + 1] & 2) != 0;
            int turn = loops ? pcm.Length - loop : 0;
            var padded = new float[Taps + pcm.Length + (loops ? 2 * Taps : 0)];
            for (int i = Taps; i < padded.Length; i++) padded[i] = (i - Taps < pcm.Length ? pcm[i - Taps] : pcm[loop + (i - Taps - pcm.Length) % turn]) / 32768f;
            return _waves[offset] = new(padded, Taps + pcm.Length + (loops ? Taps : 0), turn);
        }

        (bool All, List<Tone> Tones)? Program(int n)
        {
            if (_programs.TryGetValue(n, out var have)) return have;
            int at = n <= BitConverter.ToUInt16(_bank, _base) ? BitConverter.ToUInt16(_bank, _base + 2 + 2 * n) : 0xFFFF;
            if (at == 0xFFFF) return _programs[n] = null;
            int head = _base + at, kind = _bank[head], first = _bank[head + 6], last = _bank[head + 7];
            double level = _bank[head + 1] / 127.0;
            var tones = new List<Tone>();
            for (int i = 0; i < (kind == 0xFF ? last - first + 1 : (kind & 127) + 1); i++)
            {
                int t = head + 8 + 16 * i, offset = (_bank[t + 5] << 16 | BitConverter.ToUInt16(_bank, t + 6)) * _unit;
                if (_samples + offset + 16 > _bank.Length) continue;
                bool one = kind == 0xFF; // one tone a key
                tones.Add(new(one ? first + i : _bank[t], one ? first + i : _bank[t + 1], 16 * _bank[t + 2] - (sbyte)_bank[t + 3],
                    BitConverter.ToUInt16(_bank, t + 8), BitConverter.ToUInt16(_bank, t + 10), level * _bank[t + 12] / 127, _bank[t + 13],
                    Math.Max((int)_bank[t + 14], 0), (_bank[t + 4] & 0x80) != 0, Wave(offset)));
            }
            return _programs[n] = (kind != 0xFF && (kind & 0x80) != 0, tones);
        }

        void Press(int channel, int key, int velocity)
        {
            Release(channel, key);
            if (Program(_program[channel]) is not { } p) return;
            double v = (_velocities > 0 ? _bank[_velocities + velocity] : velocity) / 127.0 * _volume[channel] / 127 * _expression[channel] / 127;
            foreach (var t in p.Tones)
            {
                if (key < t.Lo || key > t.Hi) continue;
                int pan = Math.Clamp(t.Pan + _pan[channel] - 64, 0, 127);
                var voice = new Voice(t, channel, key, v * t.Gain * Side(pan), v * t.Gain * (pan == 0 ? 0 : Side(128 - pan)));
                Tune(voice);
                _voices.Add(voice);
                if (!p.All) break; // without layers the first tone that holds the key is the one
            }
        }

        // in sixteenths of a semitone; the chip's register counts 4096 to a sample and holds no more than four samples
        void Tune(Voice v) => v.Pitch = (int)Math.Min(0x3FFF, 4096 * 44100.0 / Rate * Math.Pow(2, (16 * v.Key + (int)(_bend[v.Channel] * v.Tone.Bend / 4) - v.Tone.Pitch) / 192));

        void Release(int channel, int key)
        {
            foreach (var v in _voices)
                if (v.Channel == channel && v.Key == key && v.Phase != 3) (v.Phase, v.Wait) = (3, 0);
        }

        public short[] Play()
        {
            Array.Fill(_volume, 127); Array.Fill(_pan, 64); Array.Fill(_expression, 127);
            var (left, right, echo) = (new List<float>(Rate * 200), new List<float>(Rate * 200), new List<float>(Rate * 200));
            int at = _start + 8, status = 0, back = -1, backStatus = 0;
            double beat = BitConverter.ToInt32(_seq, _start + 4), tempo = 500000, due = 0;
            double fade = -1; // samples left of the fade out, once round
            const double fadeFor = Rate * 7.0;
            int Number() { int v = 0; byte b; do { b = _seq[at++]; v = v << 7 | b & 127; } while (b >= 128); return v; }
            while (left.Count < Rate * 60 * 8)
            {
                due += Number() * tempo / 1e6 / beat * Rate;
                for (; due >= 1; due--)
                {
                    Mix(left, right, echo);
                    if (fade >= 0 && --fade <= 0) return Finish(left, right, echo, (int)fadeFor);
                }
                if (_seq[at] >= 0x80) status = _seq[at++];
                int channel = status & 15;
                switch (status >> 4)
                {
                    case 9: { int key = _seq[at++], v = _seq[at++]; if (v > 0) Press(channel, key, v); else Release(channel, key); break; }
                    case 8: Release(channel, _seq[at++]); break; // (as GT4 writes it: no velocity)
                    case 0xC: _program[channel] = _seq[at++]; break;
                    case 0xE: _bend[channel] = _seq[at++] - 64; foreach (var v in _voices) if (v.Channel == channel) Tune(v); break;
                    case 0xB:
                        {
                            int control = _seq[at++], v = _seq[at++];
                            if (control == 7) _volume[channel] = v;
                            else if (control == 10) _pan[channel] = v;
                            else if (control == 11) _expression[channel] = v;
                            else if (control == 99 && v == 20) (back, backStatus) = (at, status);
                            else if (control == 99 && v == 30)
                            {
                                if (fade >= 0 || back < 0) return Finish(left, right, echo, (int)Math.Min(fadeFor, left.Count));
                                (at, status, fade) = (back, backStatus, fadeFor);
                            }
                            break;
                        }
                    case 0xF:
                        {
                            int kind = _seq[at++], length = _seq[at++];
                            if (kind == 0x51) tempo = _seq[at] << 16 | _seq[at + 1] << 8 | _seq[at + 2];
                            if (kind == 0x2F) return Finish(left, right, echo, Rate / 2);
                            at += length;
                            break;
                        }
                    default: throw new InvalidDataException($"The disc's menu music has an event this doesn't know ({status:X2}).");
                }
            }
            return Finish(left, right, echo, Rate);
        }

        void Mix(List<float> left, List<float> right, List<float> echo)
        {
            float l = 0, r = 0, el = 0, er = 0;
            for (int i = _voices.Count - 1; i >= 0; i--)
            {
                var v = _voices[i];
                var wave = v.Tone.Wave;
                v.Step();
                v.Part += v.Pitch;
                v.At += v.Part >> 12;
                v.Part &= 4095;
                if (wave.Turn > 0 && v.At >= wave.End) v.At -= wave.Turn;
                if ((v.Phase == 3 && v.Level == 0) || v.At > wave.End)
                {
                    _voices[i] = _voices[^1];
                    _voices.RemoveAt(_voices.Count - 1);
                    continue;
                }
                float s = Between(wave.Pcm, v.At - Taps, v.Part, v.Pitch) * v.Level / 32768, sl = s * (float)v.Left, sr = s * (float)v.Right;
                l += sl; r += sr;
                if (v.Tone.Echo) { el += sl; er += sr; }
            }
            left.Add(l); right.Add(r); echo.Add(el); echo.Add(er);
        }

        /// <summary>The room round it, the fade and an even level.</summary>
        static short[] Finish(List<float> left, List<float> right, List<float> echo, int fade)
        {
            int n = left.Count;
            Room(echo, left, right);
            float peak = 1e-6f;
            for (int i = 0; i < n; i++) peak = Math.Max(peak, Math.Max(Math.Abs(left[i]), Math.Abs(right[i])));
            var o = new short[2 * n];
            for (int i = 0; i < n; i++)
            {
                float g = 29000 / peak * Math.Min(1f, (n - i) / (float)fade);
                (o[2 * i], o[2 * i + 1]) = ((short)(left[i] * g), (short)(right[i] * g));
            }
            return o;
        }
    }

    // ---- between two samples: spu2_filter.h's clear filter, 16 samples weighed by a windowed sinc in 256 steps. A voice
    // played faster than it was recorded takes a lower band.

    const int Taps = 16;
    static readonly int[] BandPitch = [0x1000, 0x1800, 0x2400, 0x4000];
    static readonly float[] Weights = MakeWeights();
    static float[] MakeWeights()
    {
        static double Bessel(double x) { double sum = 1, term = 1; for (int k = 1; k < 32; k++) sum += term *= x / (2 * k) * (x / (2 * k)); return sum; }
        var o = new float[BandPitch.Length * 256 * Taps];
        for (int b = 0; b < BandPitch.Length; b++)
            for (int part = 0; part < 256; part++)
            {
                var row = o.AsSpan((b * 256 + part) * Taps, Taps);
                double fc = .9 * 4096 / BandPitch[b], sum = 0;
                for (int k = 0; k < Taps; k++)
                {
                    double x = k - 7 - part / 256.0, w = x / 8.5;
                    w = (Math.Abs(w) < 1 ? Bessel(6 * Math.Sqrt(1 - w * w)) / Bessel(6) : 0) * (x == 0 ? 1 : Math.Sin(Math.PI * fc * x) / (Math.PI * fc * x));
                    row[k] = (float)w;
                    sum += w;
                }
                foreach (ref var w in row) w /= (float)sum;
            }
        return o;
    }
    internal static float Between(float[] pcm, int at, int part, int pitch)
    {
        int band = 0;
        while (band < 3 && pitch > BandPitch[band]) band++;
        ref float w = ref Weights[(band * 256 + (part >> 4)) * Taps], p = ref pcm.AsSpan(at, Taps)[0];
        return Vector256.Dot(Vector256.LoadUnsafe(ref w), Vector256.LoadUnsafe(ref p)) + Vector256.Dot(Vector256.LoadUnsafe(ref w, 8), Vector256.LoadUnsafe(ref p, 8));
    }

    // ---- the chip's reverb (spu2.cpp, ReverbStep) with the preset GT4 plays its songs in, at an eighth: it works at half the
    // rate, on a stretch of memory it goes round in. The numbers are places in it, four to a unit.

    internal static void Room(List<float> sent, List<float> left, List<float> right)
    {
        const int size = 0xDFC * 4;
        const float iir = 0x6F60 / 32768f, wall = (0xA680 - 65536) / 32768f, depth = 0xFFF / 32768f;
        float[] comb = [0x4FA8 / 32768f, (0xBCE0 - 65536) / 32768f, 0x4510 / 32768f, (0xBEF0 - 65536) / 32768f];
        var m = new float[size];
        int now = 0;
        ref float At(int unit, int more = 0) => ref m[(now + unit * 4 + more + size) % size];
        void Reflect(int to, int from, float v) { float was = At(to, -1); At(to) = (v + At(from) * wall - was) * iir + was; }
        float Combs(int a, int b, int c, int d) => comb[0] * At(a) + comb[1] * At(b) + comb[2] * At(c) + comb[3] * At(d);
        float Pass(float v, int to, int back, float k) { float old = At(to - back), w = v - k * old; At(to) = w; return w * k + old; }
        float l = 0, r = 0;
        for (int i = 0; i + 1 < left.Count; i += 2)
        {
            float inL = -(sent[2 * i] + sent[2 * i + 2]) / 2, inR = -(sent[2 * i + 1] + sent[2 * i + 3]) / 2, wasL = l, wasR = r;
            Reflect(0xDFB, 0xB59, inL);
            Reflect(0x5E9, 0x5EA, inL);
            Reflect(0xB58, 0x8DA, inR);
            Reflect(0x8D9, 0x31D, inR);
            l = Pass(Pass(Combs(0xD09, 0xBD9, 0x7EC, 0x6EF), 0x31C, 0xE3, 0x5680 / 32768f), 0x154, 0xA9, 0x52C0 / 32768f);
            r = Pass(Pass(Combs(0xA3C, 0x973, 0x4B0, 0x3D2), 0x238, 0xE3, 0x5680 / 32768f), 0xAA, 0xA9, 0x52C0 / 32768f);
            left[i] += (wasL + l) / 2 * depth; right[i] += (wasR + r) / 2 * depth;
            left[i + 1] += l * depth; right[i + 1] += r * depth;
            now = now + 1 == size ? 0 : now + 1;
        }
    }
}
