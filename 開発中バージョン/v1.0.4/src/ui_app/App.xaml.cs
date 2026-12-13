using System;
using System.Windows;
using Microsoft.Win32;
using AddyIME.App.Models;

namespace AddyIME.App;

public partial class App : Application
{
    private void Application_Startup(object sender, StartupEventArgs e)
    {
        // Silent TIP registration modes (called by installer with runasoriginaluser!)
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
            : new SettingsWindow();

        MainWindow = win;
        win.SourceInitialized += (_, _) => ThemeManager.ApplyWindowTitleBar(win, ThemeManager.IsCurrentlyDark);
        win.Show();
        win.Activate();
    }
}
