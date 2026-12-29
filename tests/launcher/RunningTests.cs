// Windows: which processes the launcher takes for the player's game ("The game is already running."), and which it ends.
// The programs stand for gt4pc.exe: the system's cmd.exe under its name, started the ways the game and its helpers are.
// The Windows workflow runs these; from Linux: dotnet publish tests/launcher/settings.csproj -r win-x64 --self-contained,
// then "settings.exe running" under Proton (which has no process that stays while it ends: its last test is Windows' own).
using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using GT4Launcher;

static class RunningTests
{
    const uint Suspended = 4, DebugOnlyThis = 2, NoWindow = 0x08000000;

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct Startup { public int cb; public string? a, b, c; public int x, y, w, h, cw, ch, fill, flags; public short show, more; public IntPtr more2, stdin, stdout, stderr; }
    [StructLayout(LayoutKind.Sequential)] struct Made { public IntPtr Process, Thread; public int Pid, Tid; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool CreateProcessW(string exe, System.Text.StringBuilder line, IntPtr a, IntPtr b, bool inherit, uint flags, IntPtr env, string? dir, ref Startup s, out Made made);
    [DllImport("kernel32.dll")] static extern bool TerminateProcess(IntPtr p, uint code);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool WaitForDebugEvent(byte[] e, uint ms);
    [DllImport("kernel32.dll")] static extern bool ContinueDebugEvent(int pid, int tid, uint how);

    static Made Start(string exe, string args, uint flags)
    {
        var s = new Startup { cb = Marshal.SizeOf<Startup>() };
        if (!CreateProcessW(exe, new($"\"{exe}\" {args}"), 0, 0, false, flags | NoWindow, 0, null, ref s, out var made)) throw new Win32Exception();
        return made;
    }
    static bool Gone(Made m, uint ms = 3000) => WaitForSingleObject(m.Process, ms) == 0;
    static void End(Made m) { TerminateProcess(m.Process, 1); CloseHandle(m.Thread); CloseHandle(m.Process); }

    public static void Run(Action<object?, object?, string> same)
    {
        var dir = Directory.CreateTempSubdirectory("gt4-running-").FullName;
        var exe = Path.Combine(dir, "gt4pc.exe");
        try
        {
            File.Copy(Path.Combine(Environment.SystemDirectory, "cmd.exe"), exe);
            same(false, Game.RunningAt(dir), "nothing runs");

            // a program that has started, waiting for its input
            Process Started(string args) => Process.Start(new ProcessStartInfo(exe, "/k rem " + args) { RedirectStandardInput = true, RedirectStandardOutput = true, CreateNoWindow = true })!;
            using (var game = Started("--boot disc.iso"))
            {
                game.StandardOutput.Read(); // (it is up)
                same(true, Game.RunningAt(dir), "the player's game");
                same(false, Game.RunningAt(Path.GetTempPath()), "of another folder");
                Game.EndHelpers(dir);
                same(false, game.WaitForExit(300), "the player's game is left alone");
                game.Kill(); game.WaitForExit();
            }
            using (var helper = Started("--list-files disc.iso out.txt"))
            {
                helper.StandardOutput.Read();
                same(false, Game.RunningAt(dir), "a helper is no game");
                Game.EndHelpers(dir);
                same(true, helper.WaitForExit(3000), "a helper left behind is ended");
            }

            // The game starts itself a second time, suspended, and lays the PS2's memory out in it (src/hal/memory.cpp). Ended
            // meanwhile, that second one stays as it is, and has no list of modules to find its file by.
            foreach (var args in new[] { "--boot disc.iso --garage", "--list-files disc.iso out.txt", "--wheel-watch" })
            {
                var half = Start(exe, args, Suspended);
                same(false, Game.RunningAt(dir), $"half started, {args}: no game");
                Game.EndHelpers(dir);
                same(true, Gone(half), $"half started, {args}: ended");
                End(half);
            }
            var starting = Start(exe, "--boot disc.iso", Suspended);
            same(true, Game.RunningAt(dir), "the player's game, half started");
            same(false, Game.RunningAt(Path.GetTempPath()), "half started, of another folder");
            Game.EndHelpers(dir);
            same(false, Gone(starting, 300), "the player's game, half started, is left alone");
            End(starting);

            // Ended, but not gone: one whose thread is still inside a graphics driver that hangs. Here a debugger holds it.
            var held = Start(exe, "/k rem --boot disc.iso", DebugOnlyThis);
            var e = new byte[256];
            for (bool killed = false; WaitForDebugEvent(e, 5000);)
            {
                int code = BitConverter.ToInt32(e, 0), pid = BitConverter.ToInt32(e, 4), tid = BitConverter.ToInt32(e, 8);
                if (code == 5 /* EXIT_PROCESS */) break; // (not continued: it stays)
                if (!killed && code == 1 /* EXCEPTION: the loader is done */) { TerminateProcess(held.Process, 1); killed = true; }
                ContinueDebugEvent(pid, tid, 0x00010002);
            }
            bool stays = !Gone(held, 0);
            if (stays || Environment.GetEnvironmentVariable("CI") is not null) same(true, stays, "a process that has ended and is not gone");
            same(false, Game.RunningAt(dir), "ended, not gone: no game");
            ContinueDebugEvent(BitConverter.ToInt32(e, 4), BitConverter.ToInt32(e, 8), 0x00010002);
            End(held);
        }
        finally
        {
            for (int i = 0; i < 20 && Directory.Exists(dir); i++)
                try { Directory.Delete(dir, true); } catch (Exception x) when (x is IOException or UnauthorizedAccessException) { Thread.Sleep(100); }
        }
    }
}
