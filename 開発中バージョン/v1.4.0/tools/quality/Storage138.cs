// Compile together with a temporary copy of the application's storage code.
using System;
using System.IO;
using System.Linq;
using AddyIME.App.Models;

static void Require(bool ok, string what)
{
    if (!ok) throw new InvalidOperationException(what);
}

string root = Environment.GetEnvironmentVariable("ADDY_TEST_PROFILE") ?? throw new Exception();
Require(args.Length == 1 && args[0] == AddyStorage.AppVersion, "wrong app version");
Require(Path.GetFileName(root).StartsWith("AddyUpgrade-", StringComparison.Ordinal), "unsafe profile");
Require(AddyStorage.DataDir == Path.Combine(root, "AddyIME"), "wrong data root");
var entries = AddyStorage.LoadUserDict();
var settings = AddyStorage.LoadSettings();
Require(entries.Any(x => x.Reading == "すすむさん" && x.Surface == "歩夢さん"), "legacy entry");
Require(AddyStorage.GetLearningCounts().unigramCount > 0, "learning count");
Require(!settings.SaveConversionHistory && !File.Exists(AddyStorage.HistoryPath), "history");
if (args[0] == "1.3.7")
{
    Require(entries.Count == 4 && entries.All(x => x.Folder == "未分類"), "default folders");
    entries.Add(new UserWordEntry {
        Reading = "りんじけんさ", Surface = "臨時検査班", Folder = "試験", Memo = "記録用 📝"
    });
    AddyStorage.SaveUserDict(entries);
    settings.MaxCandidates = 12;
    settings.AutoConvertDelayMs = 525;
    settings.UseMsImeFallback = false;
    settings.EnableLearning = false;
    settings.EnablePrediction = true;
    AddyStorage.SaveSettings(settings);
}
else
{
    Require(entries.Count == 5 && entries.Any(x => x.Reading == "りんじけんさ" && x.Surface == "臨時検査班"
            && x.Folder == "試験" && x.Memo == "記録用 📝"), "existing entries and folders");
    Require(settings.MaxCandidates == 12 && settings.AutoConvertDelayMs == 525
            && !settings.UseMsImeFallback && !settings.EnableLearning && settings.EnablePrediction, "user settings");
    AddyStorage.AddOrPromoteWord("しけんとう", "試験棟Ｂ", "名詞", "継続", "labqa", "建物");
    var now = AddyStorage.LoadUserDict();
    Require(now.Count == 6 && now.Any(x => x.Reading == "しけんとう" && x.InputKey == "labqa"
            && x.Folder == "建物" && x.Surface == "試験棟Ｂ"), "application dictionary save");
    settings.AutoConvertDelayMs = 675;
    settings.EnableDynamicConvert = false;
    AddyStorage.SaveSettings(settings);
    Require(!AddyStorage.LoadSettings().EnableDynamicConvert, "saved settings");
}
Console.WriteLine($"PASS settings storage {args[0]}");
