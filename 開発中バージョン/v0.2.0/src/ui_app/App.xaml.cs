using System;
using System.Windows;
using Microsoft.Win32;
using AddyIME.App.Models;

namespace AddyIME.App;

public partial class App : Application
{
    private void Application_Startup(object sender, StartupEventArgs e)
    {
        var settings = AddyStorage.LoadSettings();
        AddyStorage.LoadUserDict();

        ThemeManager.ApplyTheme(settings.ThemeMode);

        // Live-react to Windows Light/Dark mode switching!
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
        string reading = "";
        string surface = "";

        for (int i = 0; i < e.Args.Length; i++)
        {
            var arg = e.Args[i];
            if (arg.Equals("--quick-add", StringComparison.OrdinalIgnoreCase))
            {
                quickAdd = true;
            }
            else if (arg.Equals("--reading", StringComparison.OrdinalIgnoreCase) && i + 1 < e.Args.Length)
            {
                reading = e.Args[++i];
            }
            else if (arg.Equals("--surface", StringComparison.OrdinalIgnoreCase) && i + 1 < e.Args.Length)
            {
                surface = e.Args[++i];
            }
        }

        Window win = quickAdd
            ? new QuickAddWindow(reading, surface)
            : new SettingsWindow();

        MainWindow = win;
        win.SourceInitialized += (_, _) => ThemeManager.ApplyWindowTitleBar(win, ThemeManager.IsCurrentlyDark);
        win.Show();
        win.Activate();
    }
}
