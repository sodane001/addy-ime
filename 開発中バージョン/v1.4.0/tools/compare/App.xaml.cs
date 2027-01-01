using System.Windows;

namespace Addy.Compare;

public partial class App : Application
{
    protected override async void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);
        var window = new MainWindow();
        if (e.Args.Length > 0 && e.Args[0] == "--check")
        {
            ShutdownMode = ShutdownMode.OnExplicitShutdown;
            int code = 0;
            try
            {
                await window.CheckAsync(e.Args.Length > 1 ? e.Args[1] : null);
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine(ex.ToString());
                code = 1;
            }
            finally
            {
                window.Close();
                Shutdown(code);
            }
            return;
        }
        window.Show();
    }
}
