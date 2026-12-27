using System.Security.Cryptography;

namespace GT4Launcher;

/// <summary>
/// The cockpit view's 3D interiors, by braaap-stututu: one file, cabins.pak, beside gt4pc.exe (made by tools/cabin_pack.py,
/// read by src/host/cabin_pack.cpp). Not in the installer, being larger than the game's own files: a download when the
/// player asks for it. The file, its size and its SHA-256 are fixed here, so what arrives is what was tested; a release with
/// newer interiors has its cabins.pak attached and these three changed. The older one is offered an update then.
/// </summary>
public static class Interiors
{
    const string Release = "v0.11.0-beta"; // the release that carries it: later ones need not
    public const long Bytes = 457956234;
    const string Sha256 = "9ae2ebbe4c5211e2709fe2192502cffb9d53f192b7c56811c9eaaebc6925980d";

    public static string File => Path.Combine(Paths.GameDir, "cabins.pak");
    static string Part => File + ".part";
    static string Url => Environment.GetEnvironmentVariable("GT4_INTERIORS_URL") // (tests; it must be the same file)
        ?? $"https://github.com/{Updater.Repo}/releases/download/{Release}/cabins.pak";

    static CancellationTokenSource? _stop;

    public static object State()
    {
        var file = new FileInfo(File);
        return new
        {
            installed = file.Exists,
            current = file.Exists && file.Length == Bytes,
            bytes = Bytes,
            busy = _stop != null,
        };
    }

    /// <summary>False: the player stopped it.</summary>
    public static async Task<bool> DownloadAsync(Action<double> progress)
    {
        if (_stop != null) throw new InvalidOperationException("The interiors are already being downloaded.");
        if (Game.Running) throw new InvalidOperationException("Close the game first: it reads the interiors while it runs.");
        if (new DriveInfo(Path.GetPathRoot(Path.GetFullPath(File))!).AvailableFreeSpace < Bytes + (64L << 20))
            throw new IOException($"There isn't enough room on the game's disk: the interiors need {Bytes / 1048576} MB.");
        using var stop = _stop = new CancellationTokenSource();
        try
        {
            await Updater.DownloadAsync(Url, Bytes, Part, (p, _) => progress(p), stop.Token);
            await using (var f = System.IO.File.OpenRead(Part))
                if (f.Length != Bytes || !Convert.ToHexString(await SHA256.HashDataAsync(f, stop.Token)).Equals(Sha256, StringComparison.OrdinalIgnoreCase))
                    throw new IOException("The download didn't arrive whole. Try again.");
            if (Game.Running) throw new InvalidOperationException("The game was started meanwhile. Close it, then download the interiors again.");
            System.IO.File.Move(Part, File, true);
            return true;
        }
        catch (OperationCanceledException) when (stop.IsCancellationRequested) { return false; }
        catch (HttpIOException) { throw new IOException("The download was cut off. Try again."); }
        catch (HttpRequestException e) { throw new IOException("Couldn't download the interiors: " + e.Message); }
        finally
        {
            _stop = null;
            try { System.IO.File.Delete(Part); } catch { }
        }
    }

    public static void Stop() => _stop?.Cancel();

    public static void Remove()
    {
        if (Game.Running) throw new InvalidOperationException("Close the game first: it reads the interiors while it runs.");
        System.IO.File.Delete(File);
    }
}
