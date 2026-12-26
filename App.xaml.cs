using System;
using System.IO;
using System.Linq;
using System.Windows;
using XCustomizer.Services;

namespace XCustomizer;

public partial class App : Application
{
    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        if (e.Args.Contains("--generate-wallpaper-pack", StringComparer.OrdinalIgnoreCase))
        {
            string output = Path.Combine(AppContext.BaseDirectory, "Assets", "Wallpapers");
            BuiltInWallpaperGenerator.EnsureGenerated(output);
            Shutdown(0);
            return;
        }

        var main = new MainWindow();
        MainWindow = main;
        main.Show();
    }
}
