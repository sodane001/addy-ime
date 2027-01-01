using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Net.Http;
using System.Text.Json;
using System.Threading.Tasks;
using System.Windows;

namespace AddyIME.App.Models;

public class UpdateCheckResult
{
    public bool Success { get; set; }
    public bool IsUpdateAvailable { get; set; }
    public bool IsPrerelease { get; set; }
    public string LatestVersion { get; set; } = "";
    public string TagName { get; set; } = "";
    public string ReleaseUrl { get; set; } = "https://github.com/sodane001/addy-ime/releases";
    public string InstallerDownloadUrl { get; set; } = "";
    public string InstallerFileName { get; set; } = "";
    public string ErrorMessage { get; set; } = "";
}

public static class UpdateChecker
{
    private const string ReleasesApiUrl = "https://api.github.com/repos/sodane001/addy-ime/releases?per_page=15";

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

    // SemVer comparator supporting stable (1.2.0) and pre-release (1.2.0-pre.4, 1.2.0-pre.10)
    // Returns > 0 if a > b, < 0 if a < b, 0 if equal.
    public static int CompareSemVer(string a, string b)
    {
        static (int[] core, string[] pre) Parse(string raw)
        {
            string s = (raw ?? "").Trim().TrimStart('v', 'V');
            int dash = s.IndexOf('-');
            string coreStr = dash >= 0 ? s[..dash] : s;
            string preStr = dash >= 0 ? s[(dash + 1)..] : "";

            var coreParts = coreStr.Split('.', StringSplitOptions.RemoveEmptyEntries);
            int[] core = new int[3];
            for (int i = 0; i < Math.Min(3, coreParts.Length); i++)
            {
                int.TryParse(coreParts[i], out core[i]);
            }
            string[] pre = string.IsNullOrWhiteSpace(preStr)
                ? Array.Empty<string>()
                : preStr.Split('.', StringSplitOptions.RemoveEmptyEntries);
            return (core, pre);
        }

        var (ca, pa) = Parse(a);
        var (cb, pb) = Parse(b);

        for (int i = 0; i < 3; i++)
        {
            if (ca[i] != cb[i]) return ca[i].CompareTo(cb[i]);
        }

        // Stable release (no prerelease suffix) is ALWAYS newer than pre-release of same base version!
        if (pa.Length == 0 && pb.Length == 0) return 0;
        if (pa.Length == 0) return 1;
        if (pb.Length == 0) return -1;

        int len = Math.Max(pa.Length, pb.Length);
        for (int i = 0; i < len; i++)
        {
            if (i >= pa.Length) return -1;
            if (i >= pb.Length) return 1;
            bool aNum = int.TryParse(pa[i], out int ai);
            bool bNum = int.TryParse(pb[i], out int bi);
            if (aNum && bNum)
            {
                if (ai != bi) return ai.CompareTo(bi);
            }
            else
            {
                int cmp = string.Compare(pa[i], pb[i], StringComparison.OrdinalIgnoreCase);
                if (cmp != 0) return cmp;
            }
        }
        return 0;
    }

    public static bool ConfirmPrereleaseInstall(UpdateCheckResult info)
    {
        if (!info.IsPrerelease) return true;
        var msg =
            $"⚠️ プレリリース版（先行テスト版）のインストール確認\n\n" +
            $"Addy IME {info.TagName} は正式リリース前のテスト版（Pre-release）です。\n" +
            $"最新の機能や改善をいち早く試せますが、予期しない不具合が含まれる可能性があります。\n\n" +
            $"本当にプレリリース版 {info.TagName} をダウンロードしてインストールしますか？";
        var res = MessageBox.Show(
            msg,
            "Addy IME プレリリース版の確認",
            MessageBoxButton.YesNo,
            MessageBoxImage.Warning,
            MessageBoxResult.No);
        return res == MessageBoxResult.Yes;
    }

    public static async Task<UpdateCheckResult> CheckLatestAsync(AddySettings settings, bool isManual)
    {
        var result = new UpdateCheckResult();
        try
        {
            using var http = new HttpClient { Timeout = TimeSpan.FromSeconds(8) };
            http.DefaultRequestHeaders.Add("User-Agent", $"AddyIME/{AddyStorage.AppVersion}");
            http.DefaultRequestHeaders.Add("Accept", "application/vnd.github+json");

            using var resp = await http.GetAsync(ReleasesApiUrl);
            if (!resp.IsSuccessStatusCode)
            {
                result.ErrorMessage = $"GitHub API 応答エラー ({(int)resp.StatusCode})";
                return result;
            }

            var json = await resp.Content.ReadAsStringAsync();
            using var doc = JsonDocument.Parse(json);
            if (doc.RootElement.ValueKind != JsonValueKind.Array)
            {
                result.ErrorMessage = "GitHub Releases 応答形式が不正です。";
                return result;
            }

            UpdateCheckResult? bestStable = null;
            UpdateCheckResult? bestPre = null;

            foreach (var item in doc.RootElement.EnumerateArray())
            {
                bool isDraft = item.TryGetProperty("draft", out var dEl) && dEl.ValueKind == JsonValueKind.True;
                if (isDraft) continue;

                bool isPre = item.TryGetProperty("prerelease", out var pEl) && pEl.ValueKind == JsonValueKind.True;
                string tagName = item.TryGetProperty("tag_name", out var tagEl) ? (tagEl.GetString() ?? "") : "";
                if (string.IsNullOrWhiteSpace(tagName)) continue;

                string cleanVer = tagName.TrimStart('v', 'V').Trim();
                if (cleanVer.Contains('-')) isPre = true;

                string htmlUrl = item.TryGetProperty("html_url", out var urlEl) ? (urlEl.GetString() ?? result.ReleaseUrl) : result.ReleaseUrl;
                string dlUrl = "";
                string dlName = "";
                if (item.TryGetProperty("assets", out var assetsEl) && assetsEl.ValueKind == JsonValueKind.Array)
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

                var cand = new UpdateCheckResult
                {
                    Success = true,
                    IsPrerelease = isPre,
                    TagName = tagName,
                    LatestVersion = cleanVer,
                    ReleaseUrl = htmlUrl,
                    InstallerDownloadUrl = dlUrl,
                    InstallerFileName = dlName
                };

                if (!isPre)
                {
                    if (bestStable == null || CompareSemVer(cand.LatestVersion, bestStable.LatestVersion) > 0)
                        bestStable = cand;
                }
                else
                {
                    if (bestPre == null || CompareSemVer(cand.LatestVersion, bestPre.LatestVersion) > 0)
                        bestPre = cand;
                }
            }

            // Record check timestamp so automatic startup check runs at most once per 24 hours
            settings.LastUpdateCheckUtc = DateTime.UtcNow.ToString("O");
            AddyStorage.SaveSettings(settings);

            UpdateCheckResult? chosen = bestStable;
            if (settings.CheckPrereleases && bestPre != null)
            {
                if (chosen == null || CompareSemVer(bestPre.LatestVersion, chosen.LatestVersion) > 0)
                {
                    chosen = bestPre;
                }
            }

            if (chosen == null)
            {
                result.Success = true;
                result.IsUpdateAvailable = false;
                result.TagName = $"v{AddyStorage.AppVersion}";
                result.LatestVersion = AddyStorage.AppVersion;
                return result;
            }

            chosen.IsUpdateAvailable = CompareSemVer(chosen.LatestVersion, AddyStorage.AppVersion) > 0;
            return chosen;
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
            ? "https://github.com/sodane001/addy-ime/releases"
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
