// What the first start and the home page stand on: the experiences, the discs found, the controllers, the pictures cut out.
using System.Text;
using System.Text.Json;
using GT4Launcher;

static class StartTests
{
    public static void Run(JsonSerializerOptions web, Action<object?, object?, string> same)
    {
        Experiences(web, same);
        Launcher(same);
        DiscImages(same);
        Controllers(same);
        Presses(same);
        same("World Map 1, World Map 2, World Map 3, World Map 4, World Map 5", string.Join(", ", MenuMusic.Tracks.Select(t => t.Name)), "the menus' songs");
        Music(same);
        if (OperatingSystem.IsLinux()) Quiet(same);
        Pictures(same);
        GarageRecovery(same);
    }

    // The songs keep their high notes, get none that aren't in them, and are played in a room.
    static void Music(Action<object?, object?, string> same)
    {
        // how loud a tone of `hz` comes out (at `heard`, in decibels), recorded at `rate` and played at 48000
        static double Level(double hz, double heard, int rate)
        {
            var pcm = Enumerable.Range(0, 9000).Select(i => (float)Math.Sin(2 * Math.PI * hz * i / rate)).ToArray();
            int pitch = 4096 * rate / 48000, at = 0, part = 0;
            double re = 0, im = 0, sum = 0;
            for (int i = 0; i < 8000; i++)
            {
                double w = .5 - .5 * Math.Cos(2 * Math.PI * i / 8000), v = MenuMusic.Between(pcm, at, part, pitch) * w;
                (re, im, sum) = (re + v * Math.Cos(2 * Math.PI * heard * i / 48000), im + v * Math.Sin(2 * Math.PI * heard * i / 48000), sum + w);
                part += pitch; at += part >> 12; part &= 4095;
            }
            return 20 * Math.Log10(2 * Math.Sqrt(re * re + im * im) / sum + 1e-9);
        }
        foreach (var (hz, rate) in new[] { (1000, 48000), (10000, 48000), (3000, 24000), (7000, 24000), (4000, 16000) })
            same(true, Math.Abs(Level(hz, hz, rate)) < 1, $"a note of {hz} Hz recorded at {rate} is as loud as it was: {Level(hz, hz, rate):0.0} dB");
        foreach (var (hz, rate) in new[] { (3000, 24000), (7000, 24000), (4000, 16000) })
            same(true, Level(hz, rate - hz, rate) < -40, $"and has none of {rate - hz} Hz beside it: {Level(hz, rate - hz, rate):0.0} dB");
        List<float> sent = [.. new float[96000]], left = [.. new float[48000]], right = [.. new float[48000]];
        sent[200] = sent[201] = 1;
        MenuMusic.Room(sent, left, right);
        double Energy(List<float> x, double from, double to) => x.Skip((int)(from * 48000)).Take((int)((to - from) * 48000)).Sum(v => (double)v * v);
        same("True True True True", $"{Energy(left, 0, .1) > 0} {Energy(left, .9, 1) < Energy(left, 0, .1) / 30} {!left.SequenceEqual(right)} {left.All(v => Math.Abs(v) < .2)}", "the room: heard, soon over, wide and quiet");
    }

    // What a program of the system complains of (xrandr, each time under Wayland) doesn't show in the launcher's terminal.
    [System.Runtime.InteropServices.DllImport("libc")] static extern int dup(int fd);
    [System.Runtime.InteropServices.DllImport("libc")] static extern int dup2(int fd, int to);
    [System.Runtime.InteropServices.DllImport("libc")] static extern int close(int fd);
    static void Quiet(Action<object?, object?, string> same)
    {
        var path = Path.GetTempFileName();
        var said = "";
        using (var f = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.ReadWrite))
        {
            int own = dup(2);
            dup2((int)f.SafeFileHandle.DangerousGetHandle(), 2);
            try { said = Platform.Said("sh", "-c", "echo WARNING >&2; echo 1920x1080"); _ = Options.Resolutions(); _ = Options.InstalledFonts().Count(); }
            finally { dup2(own, 2); close(own); }
        }
        same("1920x1080", said.Trim(), "what a program said");
        same("", File.ReadAllText(path), "and what it complained of, on the launcher's terminal");
        File.Delete(path);
    }

    // An experience sets what defines it. What a player chose for themselves is never among it.
    static void Experiences(JsonSerializerOptions web, Action<object?, object?, string> same)
    {
        same("original original_hd enhanced ztune", string.Join(" ", GameSettings.Experiences.Select(x => x.Key)), "the experiences");
        string[] own = ["disc", "memoryCard", "fullscreen", "resolution", "vsync", "maxFps", "language", "padLayout", "padButtons", "wheelButtons", "wheel", "wheelRotation", "ffbGain", "ffbInvert", "drivingAids",
            "stickDeadzoneLeft", "stickDeadzoneRight", "gridCars", "lapMultiplier", "startType", "aiDrivers", "aiStrength", "raceGauge", "cockpitMirrors", "rygar", "rygarOff", "rygarOn", "rygarValues", "telemetry", "discordStatus", "launcherMusic", "launcherSounds", "launcherWindow", "launcherSetup", "wantInteriors", "wantCarPhotos"];
        foreach (var (key, profile, vspec) in GameSettings.Experiences)
        {
            var patch = GameSettings.ExperiencePatch(key, web);
            same($"{profile} {vspec}", $"{patch["profile"]} {(bool)patch["vspec"]!}", key);
            same("", string.Join(" ", own.Where(patch.ContainsKey)), $"{key} leaves alone what is the player's own");
        }
    }

    static void Launcher(Action<object?, object?, string> same)
    {
        var file = Path.GetTempFileName();
        File.WriteAllText(file, "launcher_music = 250\nlauncher_sounds = 5\nlauncher_window = strange\nlauncher_setup = true\n");
        var s = GameSettings.Load(file);
        same("100 5 auto True", $"{s.LauncherMusic} {s.LauncherSounds} {s.LauncherWindow} {s.LauncherSetup}", "the launcher's own settings");
        (s.LauncherMusic, s.LauncherWindow) = (0, "full");
        s.Save(file);
        s = GameSettings.Load(file);
        same("0 5 full True", $"{s.LauncherMusic} {s.LauncherSounds} {s.LauncherWindow} {s.LauncherSetup}", "changed and kept");
        File.WriteAllText(file, "disc = x\n");
        same(false, GameSettings.Load(file).LauncherSetup, "a new install, its disc set by the installer");
        // an older launcher's file: that player isn't asked anything, and keeps what they had
        File.WriteAllText(file, "settings_version = 4\nprofile = enhanced\ndisc = x\nmsaa = 4\nlauncher_theme = dark\n");
        s = GameSettings.Load(file);
        same("True 4", $"{s.LauncherSetup} {s.Msaa}", "a gt4.ini from before the questions");
        s.Save(file);
        same("True 4", $"{GameSettings.Load(file).LauncherSetup} {GameSettings.Load(file).Msaa}", "and once saved by this one");
        File.WriteAllText(file, "disc = x\nmsaa = 4\nlauncher_setup = false\n");
        same(false, GameSettings.Load(file).LauncherSetup, "a new player who closed it halfway is asked again");
        File.Delete(file);
    }

    static string Image(string dir, string name, string serial)
    {
        var path = Path.Combine(dir, name);
        using var f = File.Create(path);
        f.SetLength((1L << 30) + 2048); // (nothing is written of it but this)
        void At(int sector, byte[] b) { f.Position = sector * 2048L; f.Write(b); }
        var head = new byte[2048];
        head[0] = 1; "CD001"u8.CopyTo(head.AsSpan(1));
        BitConverter.GetBytes(20u).CopyTo(head, 156 + 2); BitConverter.GetBytes(2048u).CopyTo(head, 156 + 10);
        At(16, head);
        var file = "SYSTEM.CNF;1"u8;
        var root = new byte[2048];
        root[0] = (byte)(34 + file.Length); BitConverter.GetBytes(21u).CopyTo(root, 2); root[32] = (byte)file.Length; file.CopyTo(root.AsSpan(33));
        At(20, root);
        At(21, Encoding.ASCII.GetBytes($"BOOT2 = cdrom0:\\{serial};1\r\nVER = 1.01\r\nVMODE = NTSC\r\n"));
        return path;
    }

    static void DiscImages(Action<object?, object?, string> same)
    {
        var dir = Directory.CreateTempSubdirectory("gt4-discs-").FullName;
        try
        {
            string usa = Image(dir, "a.iso", "SCUS_973.28"), europe = Image(dir, "b.iso", "SCES_517.19"), other = Image(dir, "c.iso", "SLUS_200.02"), online = Image(dir, "f.iso", "SCUS_974.36"), hash = Image(dir, "d#.iso", "SCUS_973.28");
            var small = Path.Combine(dir, "e.iso"); File.WriteAllText(small, "no");
            string Said(string p) => Discs.Look(p) is var f ? $"{f.Good} {f.Note}" : "";
            same("True USA 1.01", Said(usa), "the American disc");
            same("False European version", Said(europe), "the European one");
            same("False Another game", Said(other), "another game's");
            same("False GT4 Online or a mod", Said(online), "GT4 Online's, and Spec II's");
            same("True True", $"{Discs.Problem(other) is not null} {Discs.Problem(online)?.Contains("Spec II")}", "neither can be used");
            same("False Not a disc image", Said(small), "something else");
            same(null, Discs.Problem(usa), "it can be played");
            same(true, Discs.Problem(europe)?.Contains("SCUS-97328"), "what is needed instead of the European one");
            same(true, Discs.Problem(hash)?.Contains('#'), "a # in its path, which the game can't read");
            same(true, Discs.Problem(small)?.Contains("e.iso"), "no disc image");
            string europeHash = Image(dir, "g#.iso", "SCES_517.19");
            same(null, Discs.EuropeProblem(europe), "the European disc has the European music");
            same(true, Discs.EuropeProblem(usa)?.Contains("SCES-51719"), "the American one hasn't");
            same(true, Discs.EuropeProblem(other)?.Contains("another game"), "nor has another game");
            same(true, Discs.EuropeProblem(small)?.Contains("e.iso"), "nor something else");
            same(true, Discs.EuropeProblem(europeHash)?.Contains('#'), "a # in the European one's path");
        }
        finally { Directory.Delete(dir, true); }
    }

    // A press is told at once, and a stick at rest, which is never quite still, says nothing. (Linux: a pipe stands for the controller.)
    static void Presses(Action<object?, object?, string> same)
    {
        if (!OperatingSystem.IsLinux()) return;
        var pipe = Path.Combine(Path.GetTempPath(), $"gt4-pad-{Environment.ProcessId}");
        System.Diagnostics.Process.Start("mkfifo", pipe)!.WaitForExit();
        Environment.SetEnvironmentVariable("GT4_LAUNCHER_PAD", pipe);
        var told = new System.Collections.Concurrent.BlockingCollection<(long At, JsonElement Pads)>();
        using var pads = new Pads(now => told.Add((System.Diagnostics.Stopwatch.GetTimestamp(), JsonSerializer.SerializeToElement(now))));
        try
        {
            pads.Start();
            using var f = new FileStream(pipe, FileMode.Open, FileAccess.Write, FileShare.ReadWrite, 0);
            void Event(int type, int code, int value)
            {
                var b = new byte[24];
                BitConverter.GetBytes((ushort)type).CopyTo(b, 16); BitConverter.GetBytes((ushort)code).CopyTo(b, 18); BitConverter.GetBytes(value).CopyTo(b, 20);
                f.Write(b);
            }
            same(true, told.TryTake(out var first, 2000) && first.Pads.GetArrayLength() == 1, "the controller is there");
            var late = new List<double>();
            for (int i = 0; i < 9; i++)
            {
                Thread.Sleep(20);
                long t = System.Diagnostics.Stopwatch.GetTimestamp();
                Event(1, 0x130, 1 - i % 2);
                if (!told.TryTake(out var said, 1000)) { late.Add(1000); continue; }
                late.Add(System.Diagnostics.Stopwatch.GetElapsedTime(t, said.At).TotalMilliseconds);
            }
            late.Sort();
            same(true, late[4] < 5, $"a press is told at once ({late[4]:0.0} ms)");
            foreach (var v in new[] { 200, -150, 90, 0 }) Event(3, 0, v);
            same(false, told.TryTake(out _, 100), "a stick at rest says nothing");
            pads.Fine = true;
            Event(3, 0, 400);
            same(0.01, told.TryTake(out var fine, 1000) ? fine.Pads[0].GetProperty("axes")[0].GetDouble() : -1, "where the sticks are looked at, it does");
        }
        finally { Environment.SetEnvironmentVariable("GT4_LAUNCHER_PAD", null); File.Delete(pipe); }
    }

    static void Controllers(Action<object?, object?, string> same)
    {
        const string devices = """
            I: Bus=0003 Vendor=054c Product=0ce6 Version=8111
            N: Name="Sony Interactive Entertainment DualSense Wireless Controller"
            H: Handlers=event20 js0
            B: EV=20000b
            B: KEY=7fdb000000000000 0 0 0 0
            B: ABS=3003f

            I: Bus=0003 Vendor=054c Product=0ce6 Version=8111
            N: Name="Sony Interactive Entertainment DualSense Wireless Controller Motion Sensors"
            H: Handlers=event21 js1
            B: EV=19
            B: ABS=3f

            I: Bus=0003 Vendor=054c Product=0ce6 Version=8111
            N: Name="Sony Interactive Entertainment DualSense Wireless Controller Touchpad"
            H: Handlers=event22 mouse3
            B: KEY=2420 10000 0 0 0 0
            B: ABS=260800000000003

            I: Bus=0003 Vendor=045e Product=028e Version=0114
            N: Name="Microsoft X-Box 360 pad"
            H: Handlers=event5 js2
            B: KEY=7cdb000000000000 0 0 0 0
            B: ABS=3003f

            I: Bus=0003 Vendor=046d Product=c31c Version=0110
            N: Name="Logitech USB Keyboard"
            H: Handlers=sysrq kbd event3 leds
            B: KEY=1000000000007 ff9f207ac14057ff febeffdfffefffff fffffffffffffffe
            """;
        same("/dev/input/event20 54c:ce6, /dev/input/event5 45e:28e", string.Join(", ", Pads.List(devices.Replace("            ", "")).Select(p => $"{p.Path} {p.Vendor:x}:{p.Product:x}")), "the controllers, and nothing else of theirs");
        same(false, WheelWatch.LinuxHasWheel(devices.Replace("            ", "")), "gamepads alone do not count as a wheel on Linux");
        const string wheel = """
            I: Bus=0003 Vendor=046d Product=c24f Version=0111
            N: Name="Logitech G29 Driving Force Racing Wheel"
            H: Handlers=event18 js3
            B: EV=20001b
            B: KEY=1ff 0 0 0 0 0 0 ffff00000000 0 0 0 0
            B: ABS=30027
            """;
        same(true, WheelWatch.LinuxHasWheel((devices + "\n\n" + wheel).Replace("            ", "")), "a wheel with BTN_TRIGGER is detected on Linux");
        const string pedals = """
            I: Bus=0003 Vendor=30b7 Product=0001 Version=0111
            N: Name="Sim-Lab XP1 Pedals"
            H: Handlers=event19 js4
            B: EV=b
            B: KEY=1
            B: ABS=7
            """;
        same(true, WheelWatch.LinuxHasWheel((devices + "\n\n" + pedals).Replace("            ", "")), "standalone pedals (js + ABS_X, not a standard pad) are detected on Linux");
    }

    static void Pictures(Action<object?, object?, string> same)
    {
        var rgb = new byte[8 * 6 * 3]; // red to the left, blue to the right, and one green dot
        for (int i = 0; i < 48; i++) rgb[i * 3 + (i % 8 < 4 ? 0 : 2)] = 200;
        (rgb[(2 * 8 + 5) * 3 + 1], rgb[(2 * 8 + 5) * 3 + 2]) = (240, 0);
        var file = Path.GetTempFileName();
        try
        {
            new Picture(8, 6, rgb).Write(file);
            var p = Picture.Read(file);
            same("8x6", $"{p.Width}x{p.Height}", "a picture written and read");
            same("(200, 0, 0)", p.Cut(0, 0, 4, 6).Mean.ToString(), "its left half");
            same("(0, 240, 0)", p.Cut(5, 2, 1, 1).Mean.ToString(), "one dot of it");
            same("2x1", p.Cut(6, 5, 10, 10) is var c ? $"{c.Width}x{c.Height}" : "", "cut no further than it goes");
        }
        finally { File.Delete(file); }
    }

    // The garage's run after the graphics driver was reset: a wait first, and a start that stands still is ended and made again.
    // (The run answers on its port at once, before it has the GPU: the limit has to reach as far as the Home page.)
    static void GarageRecovery(Action<object?, object?, string> same)
    {
        var dir = Directory.CreateTempSubdirectory("gt4-garage-test-").FullName;
        try
        {
            var now = new DateTime(2026, 12, 27, 12, 0, 0, DateTimeKind.Utc);
            var none = (TimeSpan.Zero, Timeout.InfiniteTimeSpan);
            var limit = TimeSpan.FromSeconds(20);
            same(none, Garage.AfterHang(Garage.SinceHang(dir, now)), "the garage: no reset, no wait and no limit");
            var mark = Path.Combine(dir, Garage.HangMark);
            File.WriteAllText(mark, "");
            foreach (var (ago, want, what) in new[] { (2, (TimeSpan.FromSeconds(4), limit), "2 s after a reset"), (30, (TimeSpan.Zero, limit), "30 s after a reset"),
                                                      (3600, none, "an hour after a reset"), (-60, none, "a mark from a clock put back") })
            {
                File.SetLastWriteTimeUtc(mark, now.AddSeconds(-ago));
                same(want, Garage.AfterHang(Garage.SinceHang(dir, now)), "the garage: " + what);
            }
        }
        finally { Directory.Delete(dir, true); }

        var soon = TimeSpan.FromMilliseconds(150);
        // stands: how many of the starts never get there
        (string Said, int Starts, int Ended) Try(int stands, TimeSpan limit, Exception? fails = null, CancellationToken stop = default)
        {
            int starts = 0, ended = 0;
            var run = Task.Run(() => Garage.Start(async own =>
            {
                if (++starts > stands) return "home";
                if (fails is not null) throw fails;
                await Task.Delay(Timeout.Infinite, own);
                return "never";
            }, _ => ended++, limit, stop));
            try { return (run.Wait(10000) ? run.Result : "stands still", starts, ended); }
            catch (AggregateException e) { return (e.InnerException!.GetType().Name, starts, ended); }
        }
        same(("home", 1, 0), Try(0, soon), "the garage: a start that gets there is left alone");
        same(("home", 2, 1), Try(1, soon), "the garage: one that stands still after a reset is ended and made again");
        same(("home", 2, 1), Try(1, soon, new IOException("closed")), "the garage: so is one that closes");
        same(("TimeoutException", 2, 1), Try(2, soon), "the garage: twice, and no more");
        same(("IOException", 1, 0), Try(1, Timeout.InfiniteTimeSpan, new IOException("closed")), "the garage: with no reset a failure is told at once, as before");
        using var stop = new CancellationTokenSource(50);
        same(("TaskCanceledException", 1, 0), Try(1, TimeSpan.FromSeconds(5), null, stop.Token), "the garage: stopped for the player's own game, it isn't started again");
    }
}
