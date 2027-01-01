using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using Microsoft.Win32;
using AddyIME.App.Models;

namespace AddyIME.App;

public partial class SettingsWindow : Window
{
    private AddySettings _settings = new();
    private List<UserWordEntry> _allWords = new();
    private bool _isLoading = true;
    private string? _recordingTarget = null;
    private UpdateCheckResult? _latestUpdateInfo = null;

    public SettingsWindow()
    {
        InitializeComponent();
        Loaded += async (_, _) =>
        {
            ThemeManager.ApplyWindowTitleBar(this, ThemeManager.IsCurrentlyDark);
            if (UpdateChecker.ShouldRunAutoCheck(_settings))
            {
                await RunUpdateCheckAsync(isManual: false);
            }
        };
        LoadAll();
    }

    private void Nav_Checked(object sender, RoutedEventArgs e)
    {
        if (PageHome == null || PageDict == null || PageShortcut == null || PageGeneral == null || PageSystem == null) return;
        PageHome.Visibility = NavHome.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageDict.Visibility = NavDict.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageGeneral.Visibility = NavGeneral.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageShortcut.Visibility = NavShortcut.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageSystem.Visibility = NavSystem.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
    }

    private void JumpToDict_Click(object sender, RoutedEventArgs e) => NavDict.IsChecked = true;
    private void JumpToGeneral_Click(object sender, RoutedEventArgs e) => NavGeneral.IsChecked = true;
    private void JumpToShortcut_Click(object sender, RoutedEventArgs e) => NavShortcut.IsChecked = true;

    private void UpdateDashboardStats()
    {
        if (DashWordCountText != null)
            DashWordCountText.Text = $"{_allWords.Count} 語";

        var (uni, bi) = AddyStorage.GetLearningCounts();
        if (DashLearnCountText != null)
            DashLearnCountText.Text = $"{uni} 件";
        if (DashBigramCountText != null)
            DashBigramCountText.Text = $"2語連想 {bi} 件 / 標準LM保護";

        bool engineRunning = Process.GetProcessesByName("AddyIME.Engine").Length > 0;
        if (DashEngineStatusText != null)
            DashEngineStatusText.Text = engineRunning ? "稼働中" : "待機中";
        if (SidebarEngineText != null)
            SidebarEngineText.Text = engineRunning ? "● 稼働中" : "○ 待機中";
    }

    private void UpdateThemeCardHighlight(string mode)
    {
        var activeBrush = (System.Windows.Media.Brush)Application.Current.Resources["AddyBlueBrush"];
        var normalBrush = (System.Windows.Media.Brush)Application.Current.Resources["AddyBorderBrush"];
        if (ThemeCardAuto != null) ThemeCardAuto.BorderBrush = (mode == "auto" || string.IsNullOrEmpty(mode)) ? activeBrush : normalBrush;
        if (ThemeCardLight != null) ThemeCardLight.BorderBrush = mode == "light" ? activeBrush : normalBrush;
        if (ThemeCardDark != null) ThemeCardDark.BorderBrush = mode == "dark" ? activeBrush : normalBrush;
    }

    private void SelectThemeMode(string mode, string label)
    {
        _settings.ThemeMode = mode;
        AddyStorage.SaveSettings(_settings);
        ThemeManager.ApplyTheme(mode);
        UpdateThemeCardHighlight(mode);
        FooterStatusText.Text = $"外観テーマを「{label}」に変更しました。";
    }

    private void ThemeCardAuto_Click(object sender, MouseButtonEventArgs e) => SelectThemeMode("auto", "システム自動");
    private void ThemeCardLight_Click(object sender, MouseButtonEventArgs e) => SelectThemeMode("light", "ライトモード");
    private void ThemeCardDark_Click(object sender, MouseButtonEventArgs e) => SelectThemeMode("dark", "ダークモード");

    private void RestartEngine_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            foreach (var p in Process.GetProcessesByName("AddyIME.Engine"))
            {
                try { p.Kill(); p.WaitForExit(1500); } catch { }
            }
            string? exeDir = Path.GetDirectoryName(Environment.ProcessPath);
            string enginePath = string.IsNullOrEmpty(exeDir) ? "" : Path.Combine(exeDir, "AddyIME.Engine.exe");
            if (File.Exists(enginePath))
            {
                Process.Start(new ProcessStartInfo(enginePath) { UseShellExecute = false, CreateNoWindow = true });
            }
            UpdateDashboardStats();
            FooterStatusText.Text = "変換エンジン Addy（AddyIME.Engine.exe）を再起動しました。";
        }
        catch (Exception ex)
        {
            FooterStatusText.Text = $"エンジン再起動に失敗しました: {ex.Message}";
        }
    }

    private void LoadAll()
    {
        _isLoading = true;
        _settings = AddyStorage.LoadSettings();
        _allWords = AddyStorage.LoadUserDict();

        QuickAddShortcutText.Text = _settings.QuickAddShortcut.Display;
        SettingsShortcutText.Text = _settings.SettingsShortcut.Display;
        MaxCandSlider.Value = _settings.MaxCandidates;
        MaxCandValueText.Text = $"{_settings.MaxCandidates} 件";
        AutoConvertCheck.IsChecked = _settings.AutoConvert;
        AutoDelaySlider.Value = _settings.AutoConvertDelayMs;
        AutoDelayValueText.Text = _settings.AutoConvertDelayMs == 0 ? "0 ms (即時)" : $"{_settings.AutoConvertDelayMs} ms";
        AutoEnglishMixCheck.IsChecked = _settings.AutoEnglishMix;
        AutoCorrectTypoCheck.IsChecked = _settings.AutoCorrectTypo;
        EnableLearningCheck.IsChecked = _settings.EnableLearning;
        EnablePredictionCheck.IsChecked = _settings.EnablePrediction;
        EnableDynamicConvertCheck.IsChecked = _settings.EnableDynamicConvert;
        EnableUndoCommitCheck.IsChecked = _settings.EnableUndoCommit;
        SaveHistoryCheck.IsChecked = _settings.SaveConversionHistory;
        CheckUpdatesCheck.IsChecked = _settings.CheckUpdatesOnStartup;
        CheckPrereleasesCheck.IsChecked = _settings.CheckPrereleases;
        RememberLastCheck.IsChecked = _settings.RememberLastCommitted;
        MsImeFallbackCheck.IsChecked = _settings.UseMsImeFallback;

        ThemeCombo.SelectedIndex = _settings.ThemeMode switch
        {
            "light" => 1,
            "dark" => 2,
            _ => 0
        };

        PunctCombo.SelectedIndex = _settings.PunctuationMode switch
        {
            "en" => 1,
            "mixed" => 2,
            _ => 0
        };

        RefreshFolders();
        RefreshGrid();
        UpdateDashboardStats();
        UpdateThemeCardHighlight(_settings.ThemeMode);
        _isLoading = false;
    }

    private void RefreshFolders()
    {
        var folders = AddyStorage.GetFolders(_allWords);
        var prevFilter = FolderFilterCombo.SelectedItem as string ?? "すべて";
        var filterItems = new List<string> { "すべて" };
        filterItems.AddRange(folders);

        bool wasLoading = _isLoading;
        _isLoading = true;
        FolderFilterCombo.ItemsSource = filterItems;
        FolderFilterCombo.SelectedItem = filterItems.Contains(prevFilter) ? prevFilter : "すべて";

        var prevAddFolder = string.IsNullOrWhiteSpace(AddFolderCombo.Text) ? "未分類" : AddFolderCombo.Text;
        AddFolderCombo.ItemsSource = folders;
        AddFolderCombo.Text = prevAddFolder;
        _isLoading = wasLoading;
    }

    private void RefreshGrid()
    {
        var q = (SearchBox?.Text ?? "").Trim();
        var selectedFolder = FolderFilterCombo?.SelectedItem as string ?? "すべて";

        IEnumerable<UserWordEntry> seq = _allWords.AsEnumerable().Reverse();
        if (!string.IsNullOrEmpty(selectedFolder) && selectedFolder != "すべて")
        {
            seq = seq.Where(w => string.Equals(w.Folder, selectedFolder, StringComparison.Ordinal));
        }
        if (!string.IsNullOrEmpty(q))
        {
            seq = seq.Where(w => w.Reading.Contains(q, StringComparison.OrdinalIgnoreCase)
                              || w.InputKey.Contains(q, StringComparison.OrdinalIgnoreCase)
                              || w.Surface.Contains(q, StringComparison.OrdinalIgnoreCase)
                              || w.Folder.Contains(q, StringComparison.OrdinalIgnoreCase)
                              || w.Memo.Contains(q, StringComparison.OrdinalIgnoreCase));
        }
        var filtered = seq.ToList();

        DictGrid.ItemsSource = filtered;
        WordCountText.Text = selectedFolder == "すべて"
            ? $"登録語句: {_allWords.Count} 件"
            : $"[{selectedFolder}] {filtered.Count} / {_allWords.Count} 件";
        if (DashWordCountText != null)
            DashWordCountText.Text = $"{_allWords.Count} 語";
    }

    private void FolderFilterCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (!_isLoading) RefreshGrid();
    }

    private void SearchBox_TextChanged(object sender, TextChangedEventArgs e)
    {
        if (!_isLoading) RefreshGrid();
    }

    private void AddForm_KeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Enter)
        {
            e.Handled = true;
            AddWord_Click(sender, e);
        }
    }

    private void AddWord_Click(object sender, RoutedEventArgs e)
    {
        var reading = AddReadingBox.Text.Trim();
        var inputKey = AddKeyBox.Text.Trim();
        var surface = AddSurfaceBox.Text.Trim();
        if ((string.IsNullOrWhiteSpace(reading) && string.IsNullOrWhiteSpace(inputKey)) || string.IsNullOrWhiteSpace(surface))
        {
            MessageBox.Show("「読み」または「入力キー」と、「追加する語句」を入力してください。", "Addy IME", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        var pos = (AddPosCombo.SelectedItem as ComboBoxItem)?.Content?.ToString() ?? "固有名詞";
        var folder = string.IsNullOrWhiteSpace(AddFolderCombo.Text) ? "未分類" : AddFolderCombo.Text.Trim();
        var memo = AddMemoBox.Text.Trim();

        AddyStorage.AddOrPromoteWord(reading, surface, pos, memo, inputKey, folder);
        _allWords = AddyStorage.LoadUserDict();
        RefreshFolders();
        RefreshGrid();

        AddReadingBox.Clear();
        AddKeyBox.Clear();
        AddSurfaceBox.Clear();
        AddMemoBox.Clear();
        AddReadingBox.Focus();
        var label = !string.IsNullOrEmpty(reading) && !string.IsNullOrEmpty(inputKey)
            ? $"{reading} / {inputKey}"
            : (!string.IsNullOrEmpty(reading) ? reading : inputKey);
        FooterStatusText.Text = $"[{folder}] 「{label} → {surface}」をユーザー辞書に追加しました。";
    }

    private void DeleteWord_Click(object sender, RoutedEventArgs e)
    {
        if (DictGrid.SelectedItem is not UserWordEntry entry)
        {
            MessageBox.Show("削除する語句を選択してください。", "Addy IME", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        _allWords.RemoveAll(x => x.Reading == entry.Reading && x.InputKey == entry.InputKey && x.Surface == entry.Surface && x.PartOfSpeech == entry.PartOfSpeech && x.Folder == entry.Folder);
        AddyStorage.SaveUserDict(_allWords);
        RefreshFolders();
        RefreshGrid();
        FooterStatusText.Text = $"「{entry.Reading} → {entry.Surface}」を削除しました。";
    }

    private void ImportTsv_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new OpenFileDialog
        {
            Title = "ユーザー辞書をインポート (TSV / テキスト)",
            Filter = "TSV / テキスト (*.tsv;*.txt)|*.tsv;*.txt|すべてのファイル (*.*)|*.*"
        };
        if (dlg.ShowDialog() != true) return;

        int added = 0;
        foreach (var raw in File.ReadAllLines(dlg.FileName, Encoding.UTF8))
        {
            var line = raw.Trim();
            if (string.IsNullOrEmpty(line) || line.StartsWith("#")) continue;
            var cols = line.Split('\t');
            if (cols.Length >= 2 && !string.IsNullOrWhiteSpace(cols[1]))
            {
                AddyStorage.AddOrPromoteWord(
                    cols[0], cols[1],
                    cols.Length >= 3 ? cols[2] : "固有名詞",
                    cols.Length >= 4 ? cols[3] : "",
                    cols.Length >= 5 ? cols[4] : "",
                    cols.Length >= 6 ? cols[5] : "未分類");
                added++;
            }
        }
        _allWords = AddyStorage.LoadUserDict();
        RefreshFolders();
        RefreshGrid();
        FooterStatusText.Text = $"{added} 件の語句をインポートしました。";
    }

    private void ExportTsv_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new SaveFileDialog
        {
            Title = "ユーザー辞書をエクスポート",
            FileName = "addy_user_dict.tsv",
            Filter = "TSV ファイル (*.tsv)|*.tsv|テキスト ファイル (*.txt)|*.txt"
        };
        if (dlg.ShowDialog() != true) return;

        File.Copy(AddyStorage.UserDictPath, dlg.FileName, true);
        FooterStatusText.Text = $"ユーザー辞書をエクスポートしました: {dlg.FileName}";
    }

    private void RecordQuickAdd_Click(object sender, RoutedEventArgs e)
    {
        _recordingTarget = "quickAdd";
        RecordingHintBanner.Visibility = Visibility.Visible;
        RecordingHintText.Text = "【語句追加ショートカット】新しいキー組み合わせを押してください（例: Ctrl + Shift + A）。Esc でキャンセルします。";
    }

    private void RecordSettings_Click(object sender, RoutedEventArgs e)
    {
        _recordingTarget = "settings";
        RecordingHintBanner.Visibility = Visibility.Visible;
        RecordingHintText.Text = "【IME設定ショートカット】新しいキー組み合わせを押してください（例: Ctrl + Shift + S）。Esc でキャンセルします。";
    }

    private void Window_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (_recordingTarget == null) return;
        e.Handled = true;

        var key = e.Key == Key.System ? e.SystemKey : e.Key;
        if (key == Key.Escape)
        {
            _recordingTarget = null;
            RecordingHintBanner.Visibility = Visibility.Collapsed;
            return;
        }

        if (key is Key.LeftCtrl or Key.RightCtrl or Key.LeftShift or Key.RightShift or Key.LeftAlt or Key.RightAlt or Key.LWin or Key.RWin)
            return;

        var mods = Keyboard.Modifiers;
        bool ctrl = mods.HasFlag(ModifierKeys.Control);
        bool shift = mods.HasFlag(ModifierKeys.Shift);
        bool alt = mods.HasFlag(ModifierKeys.Alt);

        if (!ctrl && !alt && !shift)
        {
            RecordingHintText.Text = "Ctrl / Alt / Shift のいずれかと組み合わせて指定してください。";
            return;
        }

        int vk = KeyInterop.VirtualKeyFromKey(key);
        var parts = new List<string>();
        if (ctrl) parts.Add("Ctrl");
        if (shift) parts.Add("Shift");
        if (alt) parts.Add("Alt");
        parts.Add(FormatKeyName(key));
        string display = string.Join("+", parts);

        var cfg = new ShortcutConfig { Ctrl = ctrl, Shift = shift, Alt = alt, Vk = vk, Display = display };

        if (_recordingTarget == "quickAdd")
        {
            _settings.QuickAddShortcut = cfg;
            QuickAddShortcutText.Text = display;
            FooterStatusText.Text = $"語句追加ショートカットを「{display}」に変更しました。";
        }
        else if (_recordingTarget == "settings")
        {
            _settings.SettingsShortcut = cfg;
            SettingsShortcutText.Text = display;
            FooterStatusText.Text = $"IME設定ショートカットを「{display}」に変更しました。";
        }

        AddyStorage.SaveSettings(_settings);
        _recordingTarget = null;
        RecordingHintBanner.Visibility = Visibility.Collapsed;
    }

    private static string FormatKeyName(Key key)
    {
        if (key >= Key.D0 && key <= Key.D9) return ((char)('0' + (key - Key.D0))).ToString();
        return key.ToString();
    }

    private void ResetShortcuts_Click(object sender, RoutedEventArgs e)
    {
        var def = new AddySettings();
        _settings.QuickAddShortcut = def.QuickAddShortcut;
        _settings.SettingsShortcut = def.SettingsShortcut;
        AddyStorage.SaveSettings(_settings);
        QuickAddShortcutText.Text = _settings.QuickAddShortcut.Display;
        SettingsShortcutText.Text = _settings.SettingsShortcut.Display;
        FooterStatusText.Text = "ショートカットキーをデフォルトに戻しました。";
    }

    private void SettingChanged(object sender, RoutedEventArgs e)
    {
        if (_isLoading) return;
        _settings.MaxCandidates = (int)MaxCandSlider.Value;
        MaxCandValueText.Text = $"{_settings.MaxCandidates} 件";
        _settings.AutoConvert = AutoConvertCheck.IsChecked ?? true;
        _settings.AutoConvertDelayMs = (int)AutoDelaySlider.Value;
        AutoDelayValueText.Text = _settings.AutoConvertDelayMs == 0 ? "0 ms (即時)" : $"{_settings.AutoConvertDelayMs} ms";
        _settings.AutoEnglishMix = AutoEnglishMixCheck.IsChecked ?? true;
        _settings.AutoCorrectTypo = AutoCorrectTypoCheck.IsChecked ?? true;
        _settings.EnableLearning = EnableLearningCheck.IsChecked ?? true;
        _settings.EnablePrediction = EnablePredictionCheck.IsChecked ?? true;
        _settings.EnableDynamicConvert = EnableDynamicConvertCheck.IsChecked ?? true;
        _settings.EnableUndoCommit = EnableUndoCommitCheck.IsChecked ?? true;
        _settings.SaveConversionHistory = SaveHistoryCheck.IsChecked ?? false;
        _settings.CheckUpdatesOnStartup = CheckUpdatesCheck.IsChecked ?? true;
        _settings.CheckPrereleases = CheckPrereleasesCheck.IsChecked ?? true;
        _settings.RememberLastCommitted = RememberLastCheck.IsChecked ?? true;
        _settings.UseMsImeFallback = MsImeFallbackCheck.IsChecked ?? true;
        AddyStorage.SaveSettings(_settings);
        FooterStatusText.Text = "入力設定を保存しました。";
    }

    private void ThemeCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_isLoading) return;
        if (ThemeCombo.SelectedItem is ComboBoxItem item && item.Tag is string mode)
        {
            _settings.ThemeMode = mode;
            AddyStorage.SaveSettings(_settings);
            ThemeManager.ApplyTheme(mode);
            FooterStatusText.Text = $"外観テーマを「{item.Content}」に変更しました。";
        }
    }

    private void PunctCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_isLoading) return;
        if (PunctCombo.SelectedItem is ComboBoxItem item && item.Tag is string mode)
        {
            _settings.PunctuationMode = mode;
            AddyStorage.SaveSettings(_settings);
            FooterStatusText.Text = $"句読点スタイルを「{item.Content}」に変更しました。";
        }
    }

    private void ClearLearning_Click(object sender, RoutedEventArgs e)
    {
        var res = MessageBox.Show(
            "個人の変換学習履歴（learning.tsv / bigram_learning.tsv）をクリアしますか？\n\n※ エンジン内蔵の標準学習データ（addy_lm.bin: 36,665 件）は読み取り専用で保護されており、削除されません。",
            "個人学習履歴のクリア",
            MessageBoxButton.YesNo,
            MessageBoxImage.Question,
            MessageBoxResult.No);
        if (res != MessageBoxResult.Yes) return;

        AddyStorage.ClearLearning();
        UpdateDashboardStats();
        FooterStatusText.Text = "個人学習履歴をクリアしました（標準の学習データは保護されています）。";
    }

    private void ClearCandPrefs_Click(object sender, RoutedEventArgs e)
    {
        AddyStorage.ClearCandPrefs();
        FooterStatusText.Text = "候補ウィンドウの右クリック優先度設定（固定・降格・非表示）をすべてリセットしました。";
    }

    private async System.Threading.Tasks.Task RunUpdateCheckAsync(bool isManual)
    {
        if (isManual)
        {
            CheckUpdateBtn.IsEnabled = false;
            FooterStatusText.Text = "GitHub で最新バージョンを確認しています...";
        }

        var info = await UpdateChecker.CheckLatestAsync(_settings, isManual);
        if (isManual) CheckUpdateBtn.IsEnabled = true;

        if (!info.Success)
        {
            if (isManual) FooterStatusText.Text = string.IsNullOrEmpty(info.ErrorMessage) ? "アップデート確認に失敗しました。" : info.ErrorMessage;
            return;
        }

        if (info.IsUpdateAvailable)
        {
            _latestUpdateInfo = info;
            string prefix = info.IsPrerelease ? "⚠️【プレリリース版】" : "";
            string msg = $"{prefix}Addy IME {info.TagName} が利用可能です（現在: v{AddyStorage.AppVersion}）";
            UpdateBannerText.Text = msg;
            UpdateBanner.Visibility = Visibility.Visible;
            if (HomeUpdateBannerText != null && HomeUpdateBanner != null)
            {
                HomeUpdateBannerText.Text = msg;
                HomeUpdateBanner.Visibility = Visibility.Visible;
            }
            FooterStatusText.Text = info.IsPrerelease
                ? $"プレリリース版 Addy IME {info.TagName} が見つかりました（更新前に警告確認が表示されます）。"
                : $"新しいバージョン Addy IME {info.TagName} が見つかりました。";

            if (isManual && info.IsPrerelease)
            {
                if (UpdateChecker.ConfirmPrereleaseInstall(info))
                {
                    await DownloadAndInstallCoreAsync(info);
                }
            }
        }
        else if (isManual)
        {
            UpdateBanner.Visibility = Visibility.Collapsed;
            if (HomeUpdateBanner != null) HomeUpdateBanner.Visibility = Visibility.Collapsed;
            string preLabel = info.IsPrerelease ? "（Pre-release）" : "";
            FooterStatusText.Text = $"Addy IME v{AddyStorage.AppVersion} は最新です（GitHub 最新: {info.TagName}{preLabel}）。";
        }
    }

    private async System.Threading.Tasks.Task DownloadAndInstallCoreAsync(UpdateCheckResult info)
    {
        DownloadUpdateBtn.IsEnabled = false;
        FooterStatusText.Text = $"Addy IME {info.TagName} のインストーラーをダウンロードしています...";
        try
        {
            await UpdateChecker.DownloadAndLaunchInstallerAsync(info);
            FooterStatusText.Text = "インストーラーを起動しました。画面の案内に従って更新してください。";
        }
        catch (Exception ex)
        {
            FooterStatusText.Text = $"ダウンロードに失敗しました: {ex.Message}";
            UpdateChecker.OpenReleasePage(info.ReleaseUrl);
        }
        finally
        {
            DownloadUpdateBtn.IsEnabled = true;
        }
    }

    private async void CheckUpdateNow_Click(object sender, RoutedEventArgs e)
    {
        await RunUpdateCheckAsync(isManual: true);
    }

    private async void DownloadUpdate_Click(object sender, RoutedEventArgs e)
    {
        if (_latestUpdateInfo == null) return;
        if (_latestUpdateInfo.IsPrerelease && !UpdateChecker.ConfirmPrereleaseInstall(_latestUpdateInfo))
        {
            FooterStatusText.Text = "プレリリース版のインストールをキャンセルしました。";
            return;
        }
        await DownloadAndInstallCoreAsync(_latestUpdateInfo);
    }

    private void OpenReleasePage_Click(object sender, RoutedEventArgs e)
    {
        UpdateChecker.OpenReleasePage(_latestUpdateInfo?.ReleaseUrl ?? "");
    }

    private void ExportHistory_Click(object sender, RoutedEventArgs e)
    {
        var stamp = DateTime.Now.ToString("yyyyMMdd_HHmmss");
        var dlg = new SaveFileDialog
        {
            Title = "変換履歴レポートをエクスポート",
            FileName = $"AddyIME_History_v{AddyStorage.AppVersion}_{stamp}.md",
            Filter = "Markdown レポート (*.md)|*.md|JSON データ (*.json)|*.json|TSV データ (*.tsv)|*.tsv"
        };
        if (dlg.ShowDialog() != true) return;

        int count = AddyStorage.ExportConversionHistory(dlg.FileName, _settings);
        FooterStatusText.Text = $"変換履歴 ({count} 件) とバージョン・設定情報をエクスポートしました: {dlg.FileName}";
        if (count == 0)
        {
            MessageBox.Show(
                "現在の変換履歴は 0 件ですが、バージョン・設定情報付きのレポートファイルを出力しました。\n\n履歴を記録するには「変換履歴をローカルに保存する」を ON にして入力してください。",
                "Addy IME",
                MessageBoxButton.OK,
                MessageBoxImage.Information);
        }
    }

    private void ClearHistory_Click(object sender, RoutedEventArgs e)
    {
        var res = MessageBox.Show(
            "ローカルに保存されている変換履歴をすべて削除しますか？",
            "Addy IME",
            MessageBoxButton.YesNo,
            MessageBoxImage.Question);
        if (res != MessageBoxResult.Yes) return;

        AddyStorage.ClearConversionHistory();
        FooterStatusText.Text = "変換履歴をクリアしました。";
    }

    private void ReregisterTip_Click(object sender, RoutedEventArgs e)
    {
        bool ok = TipRegistrar.RegisterForCurrentUser();
        FooterStatusText.Text = ok
            ? "Windows のキーボードレイアウト一覧 (Win+Space) に Addy IME を登録しました。"
            : "キーボード一覧への登録に失敗しました。インストーラーから再インストールをお試しください。";
    }

    private void OpenQuickAdd_Click(object sender, RoutedEventArgs e)
    {
        var win = new QuickAddWindow("", "");
        win.Owner = this;
        win.ShowDialog();
        _allWords = AddyStorage.LoadUserDict();
        RefreshFolders();
        RefreshGrid();
    }

    private void OpenTutorial_Click(object sender, RoutedEventArgs e)
    {
        var win = new TutorialWindow { Owner = this, WindowStartupLocation = WindowStartupLocation.CenterOwner };
        win.ShowDialog();
    }

    private void OpenDataFolder_Click(object sender, RoutedEventArgs e)
    {
        Process.Start(new ProcessStartInfo("explorer.exe", AddyStorage.DataDir) { UseShellExecute = true });
    }

    private void OpenModelNotices_Click(object sender, RoutedEventArgs e)
    {
        var path = System.IO.Path.Combine(AppContext.BaseDirectory, "THIRD_PARTY.txt");
        if (System.IO.File.Exists(path))
        {
            try
            {
                Process.Start(new ProcessStartInfo(path) { UseShellExecute = true });
                return;
            }
            catch (System.ComponentModel.Win32Exception) { }
        }
        MessageBox.Show(this, "学習モデルの出典とライセンスを開けませんでした。\n" + path,
            "Addy IME", MessageBoxButton.OK, MessageBoxImage.Information);
    }

    private void OpenTerms_Click(object sender, RoutedEventArgs e)
    {
        string termsPath = System.IO.Path.Combine(AppContext.BaseDirectory, "TERMS.txt");
        if (System.IO.File.Exists(termsPath))
        {
            Process.Start(new ProcessStartInfo("notepad.exe", $"\"{termsPath}\"") { UseShellExecute = true });
        }
        else
        {
            MessageBox.Show(
                "Addy IME 利用規約\n\n" +
                "・個人/商用を問わず無償で利用できます。\n" +
                "・入力内容・ユーザー辞書・変換学習履歴はすべてローカル PC（%LOCALAPPDATA%\\AddyIME）にのみ保存され、外部サーバーへの送信は一切行いません。\n" +
                "・本ソフトウェアは現状有姿（AS IS）で提供されます。",
                "Addy IME 利用規約",
                MessageBoxButton.OK,
                MessageBoxImage.Information);
        }
    }
}
