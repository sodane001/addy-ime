using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace AddyIME.App.Models;

public class ShortcutConfig
{
    [JsonPropertyName("ctrl")]
    public bool Ctrl { get; set; } = true;

    [JsonPropertyName("shift")]
    public bool Shift { get; set; } = true;

    [JsonPropertyName("alt")]
    public bool Alt { get; set; } = false;

    [JsonPropertyName("vk")]
    public int Vk { get; set; } = 0x41;

    [JsonPropertyName("display")]
    public string Display { get; set; } = "Ctrl+Shift+A";
}

public class AddySettings
{
    [JsonPropertyName("quickAddShortcut")]
    public ShortcutConfig QuickAddShortcut { get; set; } = new()
    {
        Ctrl = true, Shift = true, Alt = false, Vk = 0x41, Display = "Ctrl+Shift+A"
    };

    [JsonPropertyName("settingsShortcut")]
    public ShortcutConfig SettingsShortcut { get; set; } = new()
    {
        Ctrl = true, Shift = true, Alt = false, Vk = 0x53, Display = "Ctrl+Shift+S"
    };

    [JsonPropertyName("maxCandidates")]
    public int MaxCandidates { get; set; } = 9;

    [JsonPropertyName("rememberLastCommitted")]
    public bool RememberLastCommitted { get; set; } = true;

    [JsonPropertyName("useMsImeFallback")]
    public bool UseMsImeFallback { get; set; } = true;

    [JsonPropertyName("autoConvert")]
    public bool AutoConvert { get; set; } = true;

    [JsonPropertyName("autoConvertDelayMs")]
    public int AutoConvertDelayMs { get; set; } = 450;

    [JsonPropertyName("autoEnglishMix")]
    public bool AutoEnglishMix { get; set; } = true;

    [JsonPropertyName("autoCorrectTypo")]
    public bool AutoCorrectTypo { get; set; } = true;

    [JsonPropertyName("enableLearning")]
    public bool EnableLearning { get; set; } = true;

    [JsonPropertyName("enablePrediction")]
    public bool EnablePrediction { get; set; } = true;

    [JsonPropertyName("enableDynamicConvert")]
    public bool EnableDynamicConvert { get; set; } = true;

    [JsonPropertyName("enableUndoCommit")]
    public bool EnableUndoCommit { get; set; } = true;

    [JsonPropertyName("saveConversionHistory")]
    public bool SaveConversionHistory { get; set; } = false;

    [JsonPropertyName("checkUpdatesOnStartup")]
    public bool CheckUpdatesOnStartup { get; set; } = true;

    [JsonPropertyName("checkPrereleases")]
    public bool CheckPrereleases { get; set; } = true;

    [JsonPropertyName("lastUpdateCheckUtc")]
    public string LastUpdateCheckUtc { get; set; } = "";

    [JsonPropertyName("punctuationMode")]
    public string PunctuationMode { get; set; } = "jp"; // "jp", "en", "mixed"

    [JsonPropertyName("themeMode")]
    public string ThemeMode { get; set; } = "auto"; // "auto", "light", "dark"
}

public class UserWordEntry
{
    public string Reading { get; set; } = "";
    public string InputKey { get; set; } = "";
    public string Surface { get; set; } = "";
    public string PartOfSpeech { get; set; } = "固有名詞";
    public string Memo { get; set; } = "";
    public string Folder { get; set; } = "未分類";
}

public class ConversionHistoryEntry
{
    public string Timestamp { get; set; } = "";
    public string Version { get; set; } = "";
    public string App { get; set; } = "";
    public string Mode { get; set; } = "";
    public string RawKey { get; set; } = "";
    public string Reading { get; set; } = "";
    public string Committed { get; set; } = "";
    public string TopCandidates { get; set; } = "";
    public string PunctuationMode { get; set; } = "";
}

public static class AddyStorage
{
    public const string AppVersion = "1.2.11";

    public static string DataDir
    {
        get
        {
            var dir = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "AddyIME");
            Directory.CreateDirectory(dir);
            return dir;
        }
    }

    public static string SettingsPath => Path.Combine(DataDir, "settings.json");
    public static string UserDictPath => Path.Combine(DataDir, "user_dict.tsv");
    public static string LearningPath => Path.Combine(DataDir, "learning.tsv");
    public static string BigramLearningPath => Path.Combine(DataDir, "bigram_learning.tsv");
    public static string HistoryPath => Path.Combine(DataDir, "conversion_history.tsv");
    public static string CandPrefsPath => Path.Combine(DataDir, "cand_prefs.tsv");

    /// <summary>
    /// Marker written the first time the tutorial window is opened. The installer
    /// (AddyIME.iss: ShouldOfferTutorial) looks for this file to decide whether its
    /// finish page offers the tutorial or the settings window by default.
    /// </summary>
    public static string TutorialSeenPath => Path.Combine(DataDir, "tutorial_seen.txt");

    public static bool IsTutorialSeen => File.Exists(TutorialSeenPath);

    public static void MarkTutorialSeen()
    {
        try
        {
            if (!File.Exists(TutorialSeenPath))
            {
                File.WriteAllText(TutorialSeenPath, $"v{AppVersion}\r\n", new UTF8Encoding(false));
            }
        }
        catch { }
    }

    public static void ClearCandPrefs()
    {
        try
        {
            if (File.Exists(CandPrefsPath)) File.Delete(CandPrefsPath);
        }
        catch { }
    }

    public static void ClearLearning()
    {
        try
        {
            if (File.Exists(LearningPath)) File.Delete(LearningPath);
            if (File.Exists(BigramLearningPath)) File.Delete(BigramLearningPath);
        }
        catch { }
    }

    public static (int unigramCount, int bigramCount) GetLearningCounts()
    {
        int uni = 0, bi = 0;
        try
        {
            if (File.Exists(LearningPath))
                uni = File.ReadLines(LearningPath).Count(l => !string.IsNullOrWhiteSpace(l) && !l.StartsWith('#'));
            if (File.Exists(BigramLearningPath))
                bi = File.ReadLines(BigramLearningPath).Count(l => !string.IsNullOrWhiteSpace(l) && !l.StartsWith('#'));
        }
        catch { }
        return (uni, bi);
    }

    public static void ClearConversionHistory()
    {
        try
        {
            if (File.Exists(HistoryPath)) File.Delete(HistoryPath);
        }
        catch { }
    }

    public static List<ConversionHistoryEntry> LoadConversionHistory()
    {
        var list = new List<ConversionHistoryEntry>();
        if (!File.Exists(HistoryPath)) return list;
        try
        {
            using var fs = new FileStream(HistoryPath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
            using var sr = new StreamReader(fs, Encoding.UTF8);
            string? raw;
            while ((raw = sr.ReadLine()) != null)
            {
                var line = raw.TrimEnd('\r', '\n');
                if (string.IsNullOrWhiteSpace(line) || line.StartsWith("#")) continue;
                var cols = line.Split('\t');
                if (cols.Length < 7) continue;
                list.Add(new ConversionHistoryEntry
                {
                    Timestamp = cols[0],
                    Version = cols[1],
                    App = cols[2],
                    Mode = cols[3],
                    RawKey = cols[4],
                    Reading = cols[5],
                    Committed = cols[6],
                    TopCandidates = cols.Length >= 8 ? cols[7] : "",
                    PunctuationMode = cols.Length >= 9 ? cols[8] : ""
                });
            }
        }
        catch { }
        return list;
    }

    public static int ExportConversionHistory(string destPath, AddySettings settings)
    {
        var entries = LoadConversionHistory();
        var ext = Path.GetExtension(destPath).ToLowerInvariant();
        var exportedAt = DateTime.Now.ToString("yyyy-MM-ddTHH:mm:sszzz");
        var osVer = Environment.OSVersion.VersionString;
        var arch = Environment.Is64BitOperatingSystem ? "x64" : "x86";

        if (ext == ".json")
        {
            var payload = new
            {
                app = "Addy IME",
                version = AppVersion,
                exportedAt,
                os = osVer,
                architecture = arch,
                settings,
                entryCount = entries.Count,
                entries
            };
            var jsonOpts = new JsonSerializerOptions
            {
                WriteIndented = true,
                Encoder = System.Text.Encodings.Web.JavaScriptEncoder.UnsafeRelaxedJsonEscaping
            };
            File.WriteAllText(destPath, JsonSerializer.Serialize(payload, jsonOpts), new UTF8Encoding(false));
        }
        else if (ext == ".tsv")
        {
            var sb = new StringBuilder();
            sb.AppendLine($"# Addy IME Conversion History Export");
            sb.AppendLine($"# Version: {AppVersion}");
            sb.AppendLine($"# ExportedAt: {exportedAt}");
            sb.AppendLine($"# OS: {osVer} ({arch})");
            sb.AppendLine($"# Settings: autoConvert={settings.AutoConvert}, delayMs={settings.AutoConvertDelayMs}, autoEnglishMix={settings.AutoEnglishMix}, autoCorrectTypo={settings.AutoCorrectTypo}, enableLearning={settings.EnableLearning}, useMsImeFallback={settings.UseMsImeFallback}, punctuationMode={settings.PunctuationMode}, maxCandidates={settings.MaxCandidates}");
            sb.AppendLine("timestamp\tversion\tapp\tmode\trawKey\treading\tcommitted\ttopCandidates\tpunctuationMode");
            foreach (var e in entries)
            {
                sb.Append(Sanitize(e.Timestamp)).Append('\t')
                  .Append(Sanitize(e.Version)).Append('\t')
                  .Append(Sanitize(e.App)).Append('\t')
                  .Append(Sanitize(e.Mode)).Append('\t')
                  .Append(Sanitize(e.RawKey)).Append('\t')
                  .Append(Sanitize(e.Reading)).Append('\t')
                  .Append(Sanitize(e.Committed)).Append('\t')
                  .Append(Sanitize(e.TopCandidates)).Append('\t')
                  .AppendLine(Sanitize(e.PunctuationMode));
            }
            File.WriteAllText(destPath, sb.ToString(), new UTF8Encoding(false));
        }
        else
        {
            static string EscMd(string s) => (s ?? "").Replace("|", "\\|").Replace("\r", "").Replace("\n", " ");
            var sb = new StringBuilder();
            sb.AppendLine("# Addy IME 変換履歴レポート");
            sb.AppendLine();
            sb.AppendLine("## 環境・バージョン情報");
            sb.AppendLine($"- **Addy IME バージョン**: `v{AppVersion}`");
            sb.AppendLine($"- **エクスポート日時**: `{exportedAt}`");
            sb.AppendLine($"- **OS**: `{osVer} ({arch})`");
            sb.AppendLine($"- **記録件数**: `{entries.Count} 件`");
            sb.AppendLine();
            sb.AppendLine("## 現在の変換設定");
            sb.AppendLine($"- 自動変換 (autoConvert): `{settings.AutoConvert}` (遅延: `{settings.AutoConvertDelayMs} ms`)");
            sb.AppendLine($"- 日英混合 (autoEnglishMix): `{settings.AutoEnglishMix}`");
            sb.AppendLine($"- 誤打鍵補正 (autoCorrectTypo): `{settings.AutoCorrectTypo}`");
            sb.AppendLine($"- 変換学習 (enableLearning): `{settings.EnableLearning}`");
            sb.AppendLine($"- MS-IME フォールバック (useMsImeFallback): `{settings.UseMsImeFallback}`");
            sb.AppendLine($"- 句読点スタイル (punctuationMode): `{settings.PunctuationMode}`");
            sb.AppendLine($"- 最大候補数 (maxCandidates): `{settings.MaxCandidates}`");
            sb.AppendLine($"- 変換履歴保存 (saveConversionHistory): `{settings.SaveConversionHistory}`");
            sb.AppendLine();
            sb.AppendLine("## 変換履歴");
            if (entries.Count == 0)
            {
                sb.AppendLine("_（まだ変換履歴が記録されていません。設定で「変換履歴を保存する」を ON にして入力を行ってください。）_");
            }
            else
            {
                sb.AppendLine("| 日時 | Ver | アプリ | モード | 入力キー | 読み | 確定結果 | 上位候補 | 句読点 |");
                sb.AppendLine("|---|---|---|---|---|---|---|---|---|");
                foreach (var e in entries)
                {
                    sb.Append("| ").Append(EscMd(e.Timestamp))
                      .Append(" | ").Append(EscMd(e.Version))
                      .Append(" | ").Append(EscMd(e.App))
                      .Append(" | ").Append(EscMd(e.Mode))
                      .Append(" | ").Append(EscMd(e.RawKey))
                      .Append(" | ").Append(EscMd(e.Reading))
                      .Append(" | ").Append(EscMd(e.Committed))
                      .Append(" | ").Append(EscMd(e.TopCandidates))
                      .Append(" | ").Append(EscMd(e.PunctuationMode))
                      .AppendLine(" |");
                }
            }
            File.WriteAllText(destPath, sb.ToString(), new UTF8Encoding(false));
        }
        return entries.Count;
    }

    private static readonly JsonSerializerOptions JsonOptions = new() { WriteIndented = true };

    public static AddySettings LoadSettings()
    {
        try
        {
            if (File.Exists(SettingsPath))
            {
                var json = File.ReadAllText(SettingsPath, Encoding.UTF8);
                var parsed = JsonSerializer.Deserialize<AddySettings>(json, JsonOptions);
                if (parsed != null) return parsed;
            }
        }
        catch { }

        var def = new AddySettings();
        SaveSettings(def);
        return def;
    }

    public static void SaveSettings(AddySettings settings)
    {
        Directory.CreateDirectory(DataDir);
        var json = JsonSerializer.Serialize(settings, JsonOptions);
        File.WriteAllText(SettingsPath, json, new UTF8Encoding(false));
    }

    public static List<UserWordEntry> LoadUserDict()
    {
        var list = new List<UserWordEntry>();
        if (!File.Exists(UserDictPath))
        {
            SaveUserDict(list);
            return list;
        }

        foreach (var raw in File.ReadAllLines(UserDictPath, Encoding.UTF8))
        {
            var line = raw.TrimEnd('\r', '\n');
            if (string.IsNullOrWhiteSpace(line) || line.StartsWith("#")) continue;
            var cols = line.Split('\t');
            if (cols.Length >= 2 && !string.IsNullOrWhiteSpace(cols[1]))
            {
                var r = cols[0].Trim();
                var k = cols.Length >= 5 ? cols[4].Trim() : "";
                if (string.IsNullOrWhiteSpace(r) && string.IsNullOrWhiteSpace(k)) continue;
                var folder = cols.Length >= 6 && !string.IsNullOrWhiteSpace(cols[5]) ? cols[5].Trim() : "未分類";
                list.Add(new UserWordEntry
                {
                    Reading = r,
                    Surface = cols[1].Trim(),
                    PartOfSpeech = cols.Length >= 3 && !string.IsNullOrWhiteSpace(cols[2]) ? cols[2].Trim() : "固有名詞",
                    Memo = cols.Length >= 4 ? cols[3].Trim() : "",
                    InputKey = k,
                    Folder = folder
                });
            }
        }
        return list;
    }

    public static List<string> GetFolders(IEnumerable<UserWordEntry> entries)
    {
        var set = new HashSet<string>(StringComparer.Ordinal) { "未分類", "基本", "仕事", "プログラミング", "よく使う表現", "記号・顔文字" };
        foreach (var e in entries)
        {
            if (!string.IsNullOrWhiteSpace(e.Folder)) set.Add(e.Folder.Trim());
        }
        var result = new List<string> { "未分類" };
        result.AddRange(set.Where(f => f != "未分類").OrderBy(f => f, StringComparer.Ordinal));
        return result;
    }

    public static void SaveUserDict(IEnumerable<UserWordEntry> entries)
    {
        Directory.CreateDirectory(DataDir);
        var sb = new StringBuilder();
        sb.AppendLine("# Addy IME User Dictionary (UTF-8 TSV: Reading<TAB>Surface<TAB>PartOfSpeech<TAB>Memo<TAB>InputKey<TAB>Folder)");
        foreach (var e in entries)
        {
            if (string.IsNullOrWhiteSpace(e.Surface)) continue;
            if (string.IsNullOrWhiteSpace(e.Reading) && string.IsNullOrWhiteSpace(e.InputKey)) continue;
            sb.Append(Sanitize(e.Reading)).Append('\t')
              .Append(Sanitize(e.Surface)).Append('\t')
              .Append(Sanitize(string.IsNullOrWhiteSpace(e.PartOfSpeech) ? "固有名詞" : e.PartOfSpeech)).Append('\t')
              .Append(Sanitize(e.Memo)).Append('\t')
              .Append(Sanitize(e.InputKey)).Append('\t')
              .AppendLine(Sanitize(string.IsNullOrWhiteSpace(e.Folder) ? "未分類" : e.Folder));
        }
        File.WriteAllText(UserDictPath, sb.ToString(), new UTF8Encoding(false));
    }

    public static void AddOrPromoteWord(string reading, string surface, string pos, string memo, string inputKey = "", string folder = "未分類")
    {
        var list = LoadUserDict();
        reading = reading.Trim();
        surface = surface.Trim();
        inputKey = inputKey.Trim();
        folder = string.IsNullOrWhiteSpace(folder) ? "未分類" : folder.Trim();
        list.RemoveAll(x => x.Reading == reading && x.InputKey == inputKey && x.Surface == surface);
        list.Add(new UserWordEntry
        {
            Reading = reading,
            InputKey = inputKey,
            Surface = surface,
            PartOfSpeech = string.IsNullOrWhiteSpace(pos) ? "固有名詞" : pos.Trim(),
            Memo = memo.Trim(),
            Folder = folder
        });
        SaveUserDict(list);
    }

    private static string Sanitize(string s) => (s ?? "").Replace("\t", " ").Replace("\r", "").Replace("\n", "").Trim();
}
