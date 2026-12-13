using System;
using System.Windows;
using AddyIME.App.Models;

namespace AddyIME.App;

public partial class App : Application
{
    private void Application_Startup(object sender, StartupEventArgs e)
    {
        // Ensure settings and user dict exist
        AddyStorage.LoadSettings();
        AddyStorage.LoadUserDict();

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
        win.Show();
        win.Activate();
    }
}
