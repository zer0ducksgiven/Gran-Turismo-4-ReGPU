using System.Security.Cryptography;

namespace GT4Launcher;

/// <summary>
/// The files that aren't in the installer, being larger than the game's own: each lies beside gt4pc.exe, and the page downloads it by itself
/// where it is of use (app.js, interiorsAuto; modules.js, photosAuto), until the player stops or removes it. What had arrived when the launcher
/// closed is gone on from at the next start. The file, its size and its SHA-256 are fixed here, so what arrives is what was tested; a release with
/// a newer one has it attached and these three changed. Who has the older one is offered an update then.
/// </summary>
public static class Downloads
{
    /// <summary>The cockpit view's 3D interiors, by braaap-stututu (made by tools/cabin_pack.py, read by src/host/cabin_pack.cpp).</summary>
    public static readonly Download Interiors = new("interiors", "cabins.pak", "v0.11.0-beta", 382352211,
        "ab2b4663e55dca9598278ccdbb01fc427d9e898c32523105a814d36e13423264", "GT4_INTERIORS_URL");
    /// <summary>Rygar Edition's photos of the used cars, each in every paint (made by tools/car_photos.py, read by src/hal/rygar/car_photos.cpp).</summary>
    public static readonly Download CarPhotos = new("car pictures", "car_photos.pak", "v0.11.8-beta", 189485308,
        "90874582d77a808c578f780367db6be1a065e68efed45db3510ae27034b4ea5e", "GT4_CAR_PHOTOS_URL");
}

/// <param name="name">What messages call it, a plural.</param>
/// <param name="file">Its name, here and at the release.</param>
/// <param name="release">The release that carries it: later ones need not.</param>
/// <param name="env">Another address (tests; it must be the same file).</param>
public sealed class Download(string name, string file, string release, long bytes, string sha256, string env)
{
    public string File => Path.Combine(Paths.GameDir, file);
    string Part => File + "." + sha256[..8].ToLowerInvariant() + ".part"; // (of this version, no other)
    string Url => Environment.GetEnvironmentVariable(env) ?? $"https://github.com/{Updater.Repo}/releases/download/{release}/{file}";

    CancellationTokenSource? _stop;

    public object State()
    {
        var there = new FileInfo(File);
        return new
        {
            installed = there.Exists,
            current = there.Exists && there.Length == bytes,
            bytes,
            busy = _stop != null,
        };
    }

    /// <summary>False: the player stopped it.</summary>
    public async Task<bool> GetAsync(Action<double> progress)
    {
        if (_stop != null) throw new InvalidOperationException($"The {name} are already being downloaded.");
        foreach (var old in Directory.GetFiles(Paths.GameDir, file + ".*.part")) if (old != Part) try { System.IO.File.Delete(old); } catch { }
        if (new DriveInfo(Path.GetPathRoot(Path.GetFullPath(File))!).AvailableFreeSpace < bytes + (64L << 20) - (System.IO.File.Exists(Part) ? new FileInfo(Part).Length : 0))
            throw new IOException($"There isn't enough room on the game's disk: the {name} need {bytes / 1048576} MB.");
        using var stop = _stop = new CancellationTokenSource();
        try
        {
            await Updater.DownloadAsync(Url, bytes, Part, (p, _) => progress(p), stop.Token, true);
            bool whole;
            await using (var f = System.IO.File.OpenRead(Part))
                whole = f.Length == bytes && Convert.ToHexString(await SHA256.HashDataAsync(f, stop.Token)).Equals(sha256, StringComparison.OrdinalIgnoreCase);
            if (!whole)
            {
                Discard();
                throw new IOException("The download didn't arrive whole. Try again.");
            }
            while (System.IO.File.Exists(File) && Game.Running) await Task.Delay(2000, stop.Token); // (the game has the older one open)
            System.IO.File.Move(Part, File, true);
            return true;
        }
        catch (OperationCanceledException) when (stop.IsCancellationRequested) { Discard(); return false; }
        catch (HttpIOException) { throw new IOException("The download was cut off. Try again to go on from there."); }
        catch (HttpRequestException e) { throw new IOException($"Couldn't download the {name}: " + e.Message); }
        finally { _stop = null; }
    }

    void Discard() { try { System.IO.File.Delete(Part); } catch { } }

    public void Stop() => _stop?.Cancel();

    public void Remove()
    {
        if (Game.Running) throw new InvalidOperationException($"Close the game first: it reads the {name} while it runs.");
        System.IO.File.Delete(File);
    }
}
