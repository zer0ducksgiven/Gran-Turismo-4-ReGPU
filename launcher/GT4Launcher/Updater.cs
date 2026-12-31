using System.Diagnostics;
using System.IO.Compression;
using System.Net.Http.Headers;
using System.Text.Json;

namespace GT4Launcher;

/// <summary>
/// Updates from GitHub releases: the latest release's GT4-x.y.z-patch.zip is downloaded and unpacked over the
/// install. Files of the running launcher are renamed to *.old first (Windows lets a running exe be renamed, not
/// overwritten); the next start deletes them. On a Mac the release's GT4-ReGPU-Mac-x.y.z.zip, the whole game folder, is
/// installed instead (ApplyMac): a folder dropped onto the old one in Finder would replace it, memory cards and all.
/// Not every release carries a Mac build, so on a Mac the update walks the releases back to the newest one that does.
/// </summary>
public static class Updater
{
    public const string Repo = "zer0ducksgiven/Gran-Turismo-4-ReGPU";
    /// <summary>A release; SpecIIUrl: its GT4-SpecII-x.y.z.zip (gt4pc-specii.exe), when the release has one (SpecII.cs).
    /// SpecIIVersion: the x.y.z in that name, which can be older than the release's own (from 0.8.0 a release can
    /// carry Spec II's last build unchanged).</summary>
    public sealed record Release(string Version, string Name, string Notes, string Page, string? PatchUrl, long PatchBytes, DateTime Published,
        string? SpecIIUrl = null, long SpecIIBytes = 0, string? SpecIIName = null)
    {
        public string SpecIIVersion => SpecIIName is { } n && n.Length > "GT4-SpecII-.zip".Length
            ? n["GT4-SpecII-".Length..^".zip".Length] : Version;
    }

    static readonly HttpClient Http = MakeClient();

    static HttpClient MakeClient()
    {
        var h = new HttpClient { Timeout = TimeSpan.FromMinutes(10) };
        h.DefaultRequestHeaders.UserAgent.Add(new ProductInfoHeaderValue("GT4Launcher", InstalledVersion()));
        h.DefaultRequestHeaders.Accept.Add(new MediaTypeWithQualityHeaderValue("application/vnd.github+json"));
        return h;
    }

    /// <summary>The installed game's version: gt4pc.exe's ProductVersion, else version.txt (written by the updater), else 0.0.0.</summary>
    public static string InstalledVersion()
    {
        try
        {
            var v = File.Exists(Paths.Exe) ? FileVersionInfo.GetVersionInfo(Paths.Exe).ProductVersion : null;
            if (!string.IsNullOrWhiteSpace(v)) return v.Trim();
            // gt4pc.exe has no version resource yet: what the updater last installed
            var file = Path.Combine(Paths.Root, "version.txt");
            return File.Exists(file) ? File.ReadAllText(file).Trim() : "0.0.0";
        }
        catch { return "0.0.0"; }
    }

    /// <summary>The launcher's own version (installer/build-release.ps1 sets it): in an install gone wrong it isn't the game's.</summary>
    public static string LauncherVersion => typeof(Updater).Assembly.GetName().Version?.ToString(3) ?? "?";

    public static async Task<Release> LatestAsync()
    {
        if (Platform.Mac)
        {
            // Not every release carries a Mac build (0.11.3 has Windows and Linux only): walk the releases back,
            // newest first, to the newest one with a Mac zip that is newer than the install, so a release in
            // between without one doesn't strand Mac users on an old version. 20 is ample headroom.
            using var listed = await Http.GetAsync($"https://api.github.com/repos/{Repo}/releases?per_page=20");
            listed.EnsureSuccessStatusCode();
            using var doc = JsonDocument.Parse(await listed.Content.ReadAsStringAsync());
            var installed = InstalledVersion();
            if (doc.RootElement.ValueKind == JsonValueKind.Array)
                foreach (var r in doc.RootElement.EnumerateArray())
                {
                    if (r.TryGetProperty("prerelease", out var pre) && pre.ValueKind == JsonValueKind.True) continue; // (as /releases/latest does)
                    var release = Parse(r);
                    if (release.PatchUrl is not null && IsNewer(release.Version, installed)) return release;
                }
        }
        using var response = await Http.GetAsync($"https://api.github.com/repos/{Repo}/releases/latest");
        if (response.StatusCode == System.Net.HttpStatusCode.NotFound) throw new InvalidOperationException("No releases on GitHub yet.");
        response.EnsureSuccessStatusCode();
        using var latest = JsonDocument.Parse(await response.Content.ReadAsStringAsync());
        return Parse(latest.RootElement);
    }

    /// <summary>One release as GitHub's API describes it; PatchUrl is its platform's zip (a Mac one on a Mac).</summary>
    static Release Parse(JsonElement r)
    {
        string tag = r.GetProperty("tag_name").GetString() ?? "";
        string? url = null, specii = null, speciiName = null;
        long bytes = 0, speciiBytes = 0;
        foreach (var a in r.GetProperty("assets").EnumerateArray())
        {
            var name = a.GetProperty("name").GetString() ?? "";
            if (Platform.Mac ? name.StartsWith("GT4-ReGPU-Mac-", StringComparison.OrdinalIgnoreCase) && name.EndsWith(".zip", StringComparison.OrdinalIgnoreCase)
                : name.EndsWith("-patch.zip", StringComparison.OrdinalIgnoreCase))
            {
                url = a.GetProperty("browser_download_url").GetString();
                bytes = a.GetProperty("size").GetInt64();
            }
            else if (name.StartsWith("GT4-SpecII-", StringComparison.OrdinalIgnoreCase) && name.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
            {
                specii = a.GetProperty("browser_download_url").GetString();
                speciiBytes = a.GetProperty("size").GetInt64();
                speciiName = name;
            }
        }
        return new Release(tag.TrimStart('v', 'V'), r.GetProperty("name").GetString() ?? tag, r.GetProperty("body").GetString() ?? "",
            r.GetProperty("html_url").GetString() ?? $"https://github.com/{Repo}/releases", url, bytes,
            r.TryGetProperty("published_at", out var p) && p.ValueKind == JsonValueKind.String ? p.GetDateTime() : DateTime.MinValue,
            specii, speciiBytes, speciiName);
    }

    public static bool IsNewer(string latest, string installed) =>
        Version.TryParse(Normalise(latest), out var a) && Version.TryParse(Normalise(installed), out var b) && a > b;

    static string Normalise(string v)
    {
        var core = new string(v.TakeWhile(c => char.IsDigit(c) || c == '.').ToArray());
        return core.Count(c => c == '.') == 0 ? core + ".0" : core;
    }

    public sealed record Applied(int Files, bool LauncherChanged);

    /// <summary>Downloads the patch and unpacks it over the install. progress: 0..1 while downloading.</summary>
    public static async Task<Applied> DownloadAndApplyAsync(Release release, Action<double, string> progress)
    {
        if (release.PatchUrl is null) throw new InvalidOperationException(Platform.Mac ? "This release has no Mac version yet."
            : "This release has no patch zip. Use the installer from the release page.");
        if (Game.Running) throw new InvalidOperationException("Close the game first: its files are about to be replaced.");
        var zipPath = Path.Combine(Path.GetTempPath(), $"GT4-{release.Version}-patch.zip");
        await DownloadAsync(release.PatchUrl, release.PatchBytes, zipPath, progress);
        progress(1, "Installing");
        var applied = Apply(zipPath);
        File.WriteAllText(Path.Combine(Paths.Root, "version.txt"), release.Version);
        return applied;
    }

    /// <summary>A download to a file. progress: 0..1 and "Downloading x of y MB". resume: goes on from what the file holds already.</summary>
    public static async Task DownloadAsync(string url, long expectedBytes, string zipPath, Action<double, string> progress, CancellationToken stop = default, bool resume = false)
    {
        long done = resume && File.Exists(zipPath) ? new FileInfo(zipPath).Length : 0;
        if (done >= expectedBytes && done > 0) { if (done == expectedBytes) return; done = 0; }
        using var request = new HttpRequestMessage(HttpMethod.Get, url);
        if (done > 0) request.Headers.Range = new RangeHeaderValue(done, null);
        using (var response = await Http.SendAsync(request, HttpCompletionOption.ResponseHeadersRead, stop))
        {
            response.EnsureSuccessStatusCode();
            if (response.StatusCode != System.Net.HttpStatusCode.PartialContent || response.Content.Headers.ContentRange?.From != done) done = 0; // (all of it again)
            long total = done > 0 ? expectedBytes : response.Content.Headers.ContentLength ?? expectedBytes;
            await using var input = await response.Content.ReadAsStreamAsync(stop);
            await using var output = new FileStream(zipPath, done > 0 ? FileMode.Append : FileMode.Create);
            var buffer = new byte[1 << 16];
            using var quiet = CancellationTokenSource.CreateLinkedTokenSource(stop);
            async Task<int> Next()
            {
                quiet.CancelAfter(TimeSpan.FromMinutes(1)); // a connection that has gone quiet
                try { return await input.ReadAsync(buffer, quiet.Token); }
                catch (OperationCanceledException) when (!stop.IsCancellationRequested) { throw new HttpIOException(HttpRequestError.ConnectionError, "The connection was lost."); }
            }
            int n;
            while ((n = await Next()) > 0)
            {
                await output.WriteAsync(buffer.AsMemory(0, n), stop);
                done += n;
                if (total > 0) progress(Math.Min(1, (double)done / total), $"Downloading {done / 1048576.0:0.0} of {total / 1048576.0:0.0} MB");
            }
        }
    }

    public static Applied Apply(string zipPath, bool deleteZip = true)
    {
        if (Platform.Mac) return ApplyMac(zipPath, deleteZip);
        var root = Path.GetFullPath(Paths.Root) + Path.DirectorySeparatorChar;
        var self = Path.GetFullPath(AppContext.BaseDirectory);
        int files = 0;
        bool launcher = false;
        using var zip = ZipFile.OpenRead(zipPath);
        // check every entry before touching anything: names must stay inside the install
        var entries = new List<(ZipArchiveEntry Entry, string Target)>();
        foreach (var e in zip.Entries)
        {
            if (e.FullName.EndsWith('/') || e.FullName.EndsWith('\\')) continue;
            var name = e.FullName.Replace('\\', '/');
            if (name.Any(char.IsControl)) throw new InvalidDataException($"The patch has a broken file name ({Uri.EscapeDataString(name)}).");
            var target = Path.GetFullPath(Path.Combine(root, name));
            if (!target.StartsWith(root, StringComparison.OrdinalIgnoreCase)) throw new InvalidDataException($"The patch writes outside the install ({name}).");
            entries.Add((e, target));
        }
        foreach (var (e, target) in entries)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(target)!);
            bool ours = target.StartsWith(self, StringComparison.OrdinalIgnoreCase);
            var temp = target + ".new";
            e.ExtractToFile(temp, true);
            if (File.Exists(target) && SameFile(temp, target)) { File.Delete(temp); continue; } // unchanged
            if (File.Exists(target))
            {
                if (ours) { RenameAside(target); launcher = true; } // the running launcher's files: rename, then write the new one
                else
                {
                    try { File.Move(temp, target, true); files++; continue; }
                    catch (Exception x) when (x is UnauthorizedAccessException or IOException) { RenameAside(target); } // loaded by this process
                }
            }
            File.Move(temp, target, true);
            files++;
        }
        if (deleteZip) try { File.Delete(zipPath); } catch { }
        return new Applied(files, launcher);
    }

    const string MacFolder = "GT4-ReGPU-Mac", MacStaging = ".gt4-update", MacOldApp = ".gt4-old-launcher.app";

    /// <summary>The Mac's zip holds the whole game folder. It is unpacked beside the game by ditto, which keeps what .NET's
    /// unzip drops of an app (its signature's attributes), then moved over file by file; the launcher's own .app changes
    /// places as a whole, so its signature stays whole too. The player's files aren't in the zip and stay as they are.</summary>
    static Applied ApplyMac(string zipPath, bool deleteZip)
    {
        var root = Path.GetFullPath(Paths.Root);
        var app = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..")).TrimEnd('/');
        if (!app.EndsWith(".app", StringComparison.OrdinalIgnoreCase) || Path.GetDirectoryName(app) != root)
            throw new InvalidOperationException("The launcher isn't in the game's folder, so it can't update it. Download GT4-ReGPU-Mac from the release page.");
        var staging = Path.Combine(root, MacStaging);
        if (Directory.Exists(staging)) Directory.Delete(staging, true);
        try
        {
            Directory.CreateDirectory(staging);
            var psi = new ProcessStartInfo("/usr/bin/ditto") { UseShellExecute = false, RedirectStandardError = true };
            foreach (var a in new[] { "-x", "-k", zipPath, staging }) psi.ArgumentList.Add(a);
            using (var p = Process.Start(psi) ?? throw new InvalidOperationException("ditto didn't start."))
            {
                var error = p.StandardError.ReadToEnd();
                p.WaitForExit();
                if (p.ExitCode != 0) throw new InvalidDataException("The update couldn't be unpacked: " + error.Trim());
            }
            var from = Path.Combine(staging, MacFolder);
            var newApp = Directory.Exists(from) ? Directory.GetDirectories(from, "*.app").FirstOrDefault() : null;
            if (newApp is null || !File.Exists(Path.Combine(from, Paths.ExeName)) || !File.Exists(Path.Combine(newApp, "Contents", "MacOS", "GT4Launcher")))
                throw new InvalidDataException("The download isn't a whole Mac version of the game. Nothing was changed.");
            int files = 0;
            foreach (var f in Directory.EnumerateFiles(from, "*", SearchOption.AllDirectories).ToList())
            {
                if (f.StartsWith(newApp + "/", StringComparison.Ordinal) || Path.GetRelativePath(from, f) == "version.txt") continue;
                var target = Path.Combine(root, Path.GetRelativePath(from, f));
                if (File.Exists(target) && SameFile(f, target)) continue; // unchanged
                Directory.CreateDirectory(Path.GetDirectoryName(target)!);
                File.Move(f, target, true); // (a rename: macOS remembers a changed program's old signature by its file)
                files++;
            }
            bool launcher = !SameTree(newApp, app);
            if (launcher)
            {
                var old = Path.Combine(root, MacOldApp);
                if (Directory.Exists(old)) Directory.Delete(old, true);
                files += Directory.EnumerateFiles(newApp, "*", SearchOption.AllDirectories).Count();
                Directory.Move(app, old); // running: the next start deletes it
                try { Directory.Move(newApp, app); }
                catch { Directory.Move(old, app); throw; }
            }
            // last: an update that stopped half way is offered again
            var version = Path.Combine(from, "version.txt");
            if (File.Exists(version)) File.Move(version, Path.Combine(root, "version.txt"), true);
            if (deleteZip) try { File.Delete(zipPath); } catch { }
            return new Applied(files, launcher);
        }
        finally { try { Directory.Delete(staging, true); } catch { } }
    }

    static bool SameTree(string a, string b)
    {
        static List<string> Names(string d) => [.. Directory.EnumerateFiles(d, "*", SearchOption.AllDirectories).Select(f => Path.GetRelativePath(d, f)).Order(StringComparer.Ordinal)];
        var names = Names(a);
        return names.SequenceEqual(Names(b)) && names.All(n => SameFile(Path.Combine(a, n), Path.Combine(b, n)));
    }

    static void RenameAside(string target)
    {
        var old = target + ".old";
        if (File.Exists(old)) File.Delete(old);
        File.Move(target, old); // Windows lets a file in use be renamed, not overwritten
    }

    static bool SameFile(string a, string b)
    {
        var fa = new FileInfo(a); var fb = new FileInfo(b);
        if (fa.Length != fb.Length) return false;
        using var sa = File.OpenRead(a);
        using var sb = new FileStream(b, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        using var h = System.Security.Cryptography.SHA256.Create();
        return h.ComputeHash(sa).AsSpan().SequenceEqual(h.ComputeHash(sb));
    }

    /// <summary>Leftovers of an update (files renamed while in use, and what releases no longer have).</summary>
    public static void CleanUp()
    {
        if (Platform.Mac)
        {
            foreach (var d in new[] { MacOldApp, MacStaging })
                try { Directory.Delete(Path.Combine(Paths.Root, d), true); } catch { }
            return;
        }
        try
        {
            foreach (var dir in new[] { AppContext.BaseDirectory, Path.GetDirectoryName(Paths.Exe)! })
                if (Directory.Exists(dir))
                    foreach (var f in Directory.EnumerateFiles(dir, "*.old", SearchOption.AllDirectories))
                        try { File.Delete(f); } catch { }
            // (a script of the launcher up to 0.10.1)
            try { File.Delete(Path.Combine(AppContext.BaseDirectory, "wwwroot", "mark.js")); } catch { }
            // releases up to 0.9.9 had a 32-bit game beside the 64-bit one: an update only adds and replaces files
            if (!Platform.Linux && Game.Is64(Paths.Exe))
                foreach (var f in new[] { "gt4pc-x86.exe", "openxr_loader32.dll" })
                    try { File.Delete(Path.Combine(Paths.GameDir, f)); } catch { }
        }
        catch { }
    }
}
