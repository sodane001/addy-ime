using System;
using System.Windows;
using Microsoft.Win32;
using AddyIME.App.Models;

namespace AddyIME.App;

public partial class App : Application
{
    private async void Application_Startup(object sender, StartupEventArgs e)
    {
        // Silent TIP registration & background update-check modes
        foreach (var arg in e.Args)
        {
            if (arg.Equals("--register-tip", StringComparison.OrdinalIgnoreCase))
            {
                TipRegistrar.RegisterForCurrentUser();
                Shutdown(0);
                return;
            }
            if (arg.Equals("--unregister-tip", StringComparison.OrdinalIgnoreCase))
            {
                TipRegistrar.UnregisterForCurrentUser();
                Shutdown(0);
                return;
            }
            if (arg.Equals("--check-update", StringComparison.OrdinalIgnoreCase))
            {
                ShutdownMode = ShutdownMode.OnExplicitShutdown;
                var cfg = AddyStorage.LoadSettings();
                if (!UpdateChecker.ShouldRunAutoCheck(cfg))
                {
                    Shutdown(0);
                    return;
                }
                var info = await UpdateChecker.CheckLatestAsync(cfg, isManual: false);
                if (info.Success && info.IsUpdateAvailable)
                {
                    string msg = info.IsPrerelease
                        ? $"⚠️ プレリリース版（先行テスト版）Addy IME {info.TagName} が利用可能です（現在: v{AddyStorage.AppVersion}）。\n\n" +
                          "【注意】Pre-release は正式版前のテスト版のため、予期しない不具合が含まれる可能性があります。\n\n" +
                          "「はい」: 警告を確認してプレリリース版をダウンロード・更新\n" +
                          "「いいえ」: GitHub リリースページを開く\n" +
                          "「キャンセル」: 今回はスキップ"
                        : $"新しいバージョン Addy IME {info.TagName} が利用可能です（現在: v{AddyStorage.AppVersion}）。\n\n" +
                          "「はい」: インストーラーをダウンロードして更新\n" +
                          "「いいえ」: GitHub リリースページを開く\n" +
                          "「キャンセル」: 後で";
                    var icon = info.IsPrerelease ? MessageBoxImage.Warning : MessageBoxImage.Information;
                    var title = info.IsPrerelease ? "Addy IME プレリリース版アップデート通知" : "Addy IME アップデート通知";
                    var res = MessageBox.Show(msg, title, MessageBoxButton.YesNoCancel, icon, MessageBoxResult.Cancel);
                    if (res == MessageBoxResult.Yes)
                    {
                        if (!info.IsPrerelease || UpdateChecker.ConfirmPrereleaseInstall(info))
                        {
                            try { await UpdateChecker.DownloadAndLaunchInstallerAsync(info); }
                            catch { UpdateChecker.OpenReleasePage(info.ReleaseUrl); }
                        }
                    }
                    else if (res == MessageBoxResult.No)
                    {
                        UpdateChecker.OpenReleasePage(info.ReleaseUrl);
                    }
                }
                Shutdown(0);
                return;
            }
        }

        var settings = AddyStorage.LoadSettings();
        AddyStorage.LoadUserDict();

        ThemeManager.ApplyTheme(settings.ThemeMode);

        SystemEvents.UserPreferenceChanged += (_, args) =>
        {
            if (args.Category == UserPreferenceCategory.General)
            {
                Dispatcher.Invoke(() =>
                {
                    var latest = AddyStorage.LoadSettings();
                    ThemeManager.ApplyTheme(latest.ThemeMode);
                });
            }
        };

        bool quickAdd = false;
        bool tutorial = false;
        string reading = "";
        string surface = "";
        string inputKey = "";

        for (int i = 0; i < e.Args.Length; i++)
        {
            var arg = e.Args[i];
            if (arg.Equals("--quick-add", StringComparison.OrdinalIgnoreCase))
            {
                quickAdd = true;
            }
            else if (arg.Equals("--tutorial", StringComparison.OrdinalIgnoreCase))
            {
                // Installer finish page / Start menu "Addy IME チュートリアル"
                tutorial = true;
            }
            else if (arg.Equals("--reading", StringComparison.OrdinalIgnoreCase) && i + 1 < e.Args.Length)
            {
                reading = e.Args[++i];
            }
            else if (arg.Equals("--surface", StringComparison.OrdinalIgnoreCase) && i + 1 < e.Args.Length)
            {
                surface = e.Args[++i];
            }
            else if (arg.Equals("--key", StringComparison.OrdinalIgnoreCase) && i + 1 < e.Args.Length)
            {
                inputKey = e.Args[++i];
            }
        }

        Window win = quickAdd
            ? new QuickAddWindow(reading, surface, inputKey)
            : tutorial
                ? new TutorialWindow()
                : new SettingsWindow();

        MainWindow = win;
        win.SourceInitialized += (_, _) => ThemeManager.ApplyWindowTitleBar(win, ThemeManager.IsCurrentlyDark);
        win.Show();
        win.Activate();
    }
}
