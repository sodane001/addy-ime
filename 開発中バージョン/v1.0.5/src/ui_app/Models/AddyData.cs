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

public static class AddyStorage
{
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

    public static void ClearLearning()
    {
        try
        {
            if (File.Exists(LearningPath)) File.Delete(LearningPath);
        }
        catch { }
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
            list.Add(new UserWordEntry
            {
                Reading = "あでぃ",
                InputKey = "addy",
                Surface = "Addy IME",
                PartOfSpeech = "固有名詞",
                Memo = "初期サンプル"
            });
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
        var set = new HashSet<string>(StringComparer.Ordinal) { "未分類", "仕事", "プログラミング", "よく使う表現" };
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
