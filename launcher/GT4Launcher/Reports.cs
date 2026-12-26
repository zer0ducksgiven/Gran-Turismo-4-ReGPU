using System.Diagnostics;
using System.IO.Compression;
using System.Net.Http.Headers;
using System.Net.Http.Json;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using Microsoft.Win32;

namespace GT4Launcher;

// The page displays this exact attachment. Do not reopen a different session at send time.
public static class Reports
{
    // GT4_REPORTS_URL points the launcher at the local test receiver.
    static readonly string Endpoint = Environment.GetEnvironmentVariable("GT4_REPORTS_URL") ?? "https://gt4-reports.fm2-reports.workers.dev/v1/report";
    static string? preview;

    // Only the current launch attempt. A failed start must not attach an older game's log.
    internal sealed record Attempt(DateTime StartedUtc, bool Legacy, string Result);
    internal static volatile Attempt? Latest;

    static readonly HttpClient Http = MakeClient();

    static HttpClient MakeClient()
    {
        var h = new HttpClient(new HttpClientHandler { AllowAutoRedirect = false }) { Timeout = TimeSpan.FromSeconds(60) };
        h.DefaultRequestHeaders.UserAgent.Add(new ProductInfoHeaderValue("GT4Launcher", Updater.InstalledVersion()));
        return h;
    }

    /// <summary>
    /// The user and computer names out of a log: paths (C:\Users\name, a Mac's /Users/name, Wine's Z:\home\name and
    /// /home/name), and the names anywhere else they appear.
    /// </summary>
    public static string Redact(string text)
    {
        text = Regex.Replace(text, @"(?i)((?:[A-Z]:)?[\\/](?:Users|Documents and Settings)[\\/])[^\\/\r\n""]+", "$1<user>");
        text = Regex.Replace(text, @"(?i)((?:[A-Z]:)?[\\/]home[\\/])[^\\/\r\n""]+", "$1<user>");
        foreach (var (name, mark) in new[] { (Environment.UserName, "<user>"), (Environment.MachineName, "<pc>") })
            if (name.Length >= 3) // shorter names would hit ordinary words
                text = Regex.Replace(text, @"(?i)(?<![A-Za-z0-9])" + Regex.Escape(name) + @"(?![A-Za-z0-9])", mark);
        return text;
    }

    public static string? LogPreview()
    {
        preview = null;
        var attempt = Latest;
        try
        {
            var path = GameLog();
            if (attempt != null && (!File.Exists(path) || File.GetLastWriteTimeUtc(path) < attempt.StartedUtc))
                return preview = Diagnostics.Build([], attempt.Legacy, Updater.LauncherVersion, attempt.Result);
            if (!File.Exists(path)) return null;
            using var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            using var r = new StreamReader(f, Encoding.UTF8);
            var text = Diagnostics.Build(Records(r, f), path == SpecII.Log, Updater.LauncherVersion,
                attempt?.Legacy == (path == SpecII.Log) ? attempt?.Result : null);
            return preview = text.Length <= 60000 ? text : null;
        }
        catch (IOException) { return null; }
        catch (UnauthorizedAccessException) { return null; }
    }

    // Keep startup diagnostics as well as the most recent events, even after a noisy run.
    static IEnumerable<string> Records(StreamReader r, FileStream f)
    {
        const int block = 2 << 20;
        var length = f.Length;
        bool skip = length > 2 * block;
        while (r.ReadLine() is { } line)
        {
            yield return line;
            if (skip && f.Position >= block)
            {
                skip = false;
                r.DiscardBufferedData();
                f.Position = length - block;
                r.ReadLine();
            }
            if (f.Position > length) break;
        }
    }

    /// <summary>The gt4.log of the game played last: the retail game's, or Spec II's (specii\gt4.log).</summary>
    static string GameLog()
    {
        var log = Paths.Log;
        return File.Exists(SpecII.Log) && (!File.Exists(log) || File.GetLastWriteTimeUtc(SpecII.Log) > File.GetLastWriteTimeUtc(log)) ? SpecII.Log : log;
    }

    static string Gzip64(string text)
    {
        using var ms = new MemoryStream();
        using (var gz = new GZipStream(ms, CompressionLevel.SmallestSize))
            gz.Write(Encoding.UTF8.GetBytes(text));
        return Convert.ToBase64String(ms.ToArray());
    }

    public sealed record SystemInfo(string Os, string Gpu, string Driver);

    static readonly Lazy<SystemInfo> system = new(() => OperatingSystem.IsWindows() ? ProbeSystem()
        : Platform.Mac ? new SystemInfo($"macOS {Environment.OSVersion.Version}", Sysctl("machdep.cpu.brand_string"), $"{Sysctl("hw.model")}, {(long.TryParse(Sysctl("hw.memsize"), out var m) ? m >> 30 : 0)} GB")
        : new SystemInfo("Linux", "", ""));

    static string Sysctl(string name)
    {
        try
        {
            using var p = Process.Start(new ProcessStartInfo("/usr/sbin/sysctl", ["-n", name]) { UseShellExecute = false, RedirectStandardOutput = true });
            return p?.StandardOutput.ReadToEnd().Trim() ?? "";
        }
        catch { return ""; }
    }

    /// <summary>The OS, the GPU and its driver, as Device Manager lists them.</summary>
    public static SystemInfo GetSystem() => system.Value;

    [System.Runtime.Versioning.SupportedOSPlatform("windows")]
    static SystemInfo ProbeSystem()
    {
        string os = "Windows";
        try
        {
            using var key = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion");
            var build = int.TryParse(key?.GetValue("CurrentBuildNumber") as string, out var b) ? b : Environment.OSVersion.Version.Build;
            var name = build >= 22000 ? "Windows 11" : "Windows 10";
            os = $"{name} {key?.GetValue("DisplayVersion") ?? ""} (build {build}.{key?.GetValue("UBR") ?? 0})".Replace("  ", " ");
        }
        catch { }

        string gpu = "", driver = "";
        try
        {
            // The display adapter class: the first one with a driver.
            using var cls = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}");
            foreach (var sub in cls?.GetSubKeyNames() ?? [])
            {
                if (!int.TryParse(sub, out _))
                    continue;
                using var k = cls!.OpenSubKey(sub);
                if (k?.GetValue("DriverDesc") is string desc && !desc.Contains("Basic", StringComparison.OrdinalIgnoreCase))
                {
                    gpu = desc;
                    driver = $"{k.GetValue("DriverVersion")} ({k.GetValue("DriverDate")})";
                    break;
                }
            }
        }
        catch { }
        return new SystemInfo(os, gpu, driver);
    }

    static async Task<string> SendAsync(object payload, bool privateFiles)
    {
        // Require a receiver that understands the structured preview before sending it or contact details.
        var endpoint = Endpoint;
        if (privateFiles)
        {
            endpoint = Endpoint.Replace("/v1/report", "/v2/report", StringComparison.Ordinal);
            using var check = await Http.GetAsync(endpoint);
            if (!check.IsSuccessStatusCode || !check.Headers.TryGetValues("GT4-Private-Files", out var versions) || !versions.Contains("2"))
                throw new InvalidOperationException("Diagnostic reporting is unavailable. Try later, or turn off Include gt4.log and leave Contact empty.");
        }
        using var res = await Http.PostAsJsonAsync(endpoint, payload);
        var body = await res.Content.ReadAsStringAsync();
        if (!res.IsSuccessStatusCode)
        {
            string? error = null;
            try { error = JsonDocument.Parse(body).RootElement.GetProperty("error").GetString(); } catch { }
            throw new InvalidOperationException(error ?? $"The reports server answered {(int)res.StatusCode}.");
        }
        return JsonDocument.Parse(body).RootElement.GetProperty("id").GetString() ?? "";
    }

    /// <summary>Sends a bug report; returns its id on the server.</summary>
    public static Task<string> SendBugAsync(string title, string description, string contact, bool withLog)
    {
        if (string.IsNullOrWhiteSpace(title)) throw new ArgumentException("Give the report a short title.");
        if (string.IsNullOrWhiteSpace(description)) throw new ArgumentException("Say what happened.");
        var log = withLog ? preview : null;
        return SendAsync(new
        {
            kind = "bug",
            title = Redact(title.Trim()),
            description = Redact(description.Trim()),
            contact = contact.Trim(),
            version = Updater.InstalledVersion(),
            system = GetSystem(),
            log = log is null ? null : Gzip64(log),
        }, log != null || !string.IsNullOrWhiteSpace(contact));
    }
}
