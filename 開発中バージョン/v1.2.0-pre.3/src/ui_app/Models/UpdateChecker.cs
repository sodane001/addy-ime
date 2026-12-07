using System;
using System.Diagnostics;
using System.IO;
using System.Net.Http;
using System.Text.Json;
using System.Threading.Tasks;

namespace AddyIME.App.Models;

public class UpdateCheckResult
{
    public bool Success { get; set; }
    public bool IsUpdateAvailable { get; set; }
    public string LatestVersion { get; set; } = "";
    public string TagName { get; set; } = "";
    public string ReleaseUrl { get; set; } = "https://github.com/sodane001/addy-ime/releases/latest";
    public string InstallerDownloadUrl { get; set; } = "";
    public string InstallerFileName { get; set; } = "";
    public string ErrorMessage { get; set; } = "";
}

public static class UpdateChecker
{
    private const string LatestReleaseApiUrl = "https://api.github.com/repos/sodane001/addy-ime/releases/latest";

    public static bool ShouldRunAutoCheck(AddySettings settings)
    {
        if (!settings.CheckUpdatesOnStartup) return false;
        if (string.IsNullOrWhiteSpace(settings.LastUpdateCheckUtc)) return true;
        if (DateTime.TryParse(settings.LastUpdateCheckUtc, null,
            System.Globalization.DateTimeStyles.RoundtripKind, out var lastUtc))
        {
            return (DateTime.UtcNow - lastUtc.ToUniversalTime()).TotalHours >= 24.0;
        }
        return true;
    }

    public static async Task<UpdateCheckResult> CheckLatestAsync(AddySettings settings, bool isManual)
    {
        var result = new UpdateCheckResult();
        try
        {
            using var http = new HttpClient { Timeout = TimeSpan.FromSeconds(6) };
            http.DefaultRequestHeaders.Add("User-Agent", $"AddyIME/{AddyStorage.AppVersion}");
            http.DefaultRequestHeaders.Add("Accept", "application/vnd.github+json");

            using var resp = await http.GetAsync(LatestReleaseApiUrl);
            if (!resp.IsSuccessStatusCode)
            {
                result.ErrorMessage = $"GitHub API 応答エラー ({(int)resp.StatusCode})";
                return result;
            }

            var json = await resp.Content.ReadAsStringAsync();
            using var doc = JsonDocument.Parse(json);
            var root = doc.RootElement;

            string tagName = root.TryGetProperty("tag_name", out var tagEl) ? (tagEl.GetString() ?? "") : "";
            string htmlUrl = root.TryGetProperty("html_url", out var urlEl) ? (urlEl.GetString() ?? result.ReleaseUrl) : result.ReleaseUrl;
            string cleanLatest = tagName.TrimStart('v', 'V').Trim();

            string dlUrl = "";
            string dlName = "";
            if (root.TryGetProperty("assets", out var assetsEl) && assetsEl.ValueKind == JsonValueKind.Array)
            {
                foreach (var asset in assetsEl.EnumerateArray())
                {
                    var name = asset.TryGetProperty("name", out var nEl) ? (nEl.GetString() ?? "") : "";
                    var bUrl = asset.TryGetProperty("browser_download_url", out var bEl) ? (bEl.GetString() ?? "") : "";
                    if (name.EndsWith(".exe", StringComparison.OrdinalIgnoreCase) && !string.IsNullOrEmpty(bUrl))
                    {
                        dlUrl = bUrl;
                        dlName = name;
                        break;
                    }
                }
            }

            // Record check timestamp so automatic startup check runs at most once per 24 hours
            settings.LastUpdateCheckUtc = DateTime.UtcNow.ToString("O");
            AddyStorage.SaveSettings(settings);

            result.Success = true;
            result.TagName = string.IsNullOrEmpty(tagName) ? $"v{cleanLatest}" : tagName;
            result.LatestVersion = cleanLatest;
            result.ReleaseUrl = htmlUrl;
            result.InstallerDownloadUrl = dlUrl;
            result.InstallerFileName = dlName;

            if (Version.TryParse(AddyStorage.AppVersion, out var curVer) &&
                Version.TryParse(cleanLatest, out var latVer))
            {
                result.IsUpdateAvailable = latVer > curVer;
            }
            return result;
        }
        catch (Exception ex)
        {
            result.ErrorMessage = isManual ? $"通信エラー: {ex.Message}" : "";
            return result;
        }
    }

    public static void OpenReleasePage(string url)
    {
        var target = string.IsNullOrWhiteSpace(url)
            ? "https://github.com/sodane001/addy-ime/releases/latest"
            : url;
        Process.Start(new ProcessStartInfo(target) { UseShellExecute = true });
    }

    public static async Task<bool> DownloadAndLaunchInstallerAsync(UpdateCheckResult info)
    {
        if (string.IsNullOrWhiteSpace(info.InstallerDownloadUrl))
        {
            OpenReleasePage(info.ReleaseUrl);
            return false;
        }

        string fileName = string.IsNullOrWhiteSpace(info.InstallerFileName)
            ? $"AddyIME_Setup_{info.TagName}.exe"
            : info.InstallerFileName;
        string destPath = Path.Combine(Path.GetTempPath(), fileName);

        using var http = new HttpClient { Timeout = TimeSpan.FromMinutes(3) };
        http.DefaultRequestHeaders.Add("User-Agent", $"AddyIME/{AddyStorage.AppVersion}");

        using var resp = await http.GetAsync(info.InstallerDownloadUrl, HttpCompletionOption.ResponseHeadersRead);
        resp.EnsureSuccessStatusCode();

        await using (var src = await resp.Content.ReadAsStreamAsync())
        await using (var dst = new FileStream(destPath, FileMode.Create, FileAccess.Write, FileShare.None))
        {
            await src.CopyToAsync(dst);
        }

        Process.Start(new ProcessStartInfo(destPath) { UseShellExecute = true });
        return true;
    }
}
