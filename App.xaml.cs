using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Threading;
using XCustomizer.Services;

namespace XCustomizer;

public partial class App : Application
{
    protected override void OnStartup(StartupEventArgs e)
    {
        DispatcherUnhandledException += (_, args) =>
        {
            StartupDiagnostics.Write("WPF dispatcher", args.Exception);
            MessageBox.Show(
                $"X-Customizer столкнулся с ошибкой. Подробности записаны в файл:\n{StartupDiagnostics.LogPath}\n\n{args.Exception.Message}",
                "X-Customizer — ошибка",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
            args.Handled = true;
        };

        AppDomain.CurrentDomain.UnhandledException += (_, args) =>
        {
            if (args.ExceptionObject is Exception ex)
                StartupDiagnostics.Write("AppDomain", ex);
        };

        TaskScheduler.UnobservedTaskException += (_, args) =>
        {
            StartupDiagnostics.Write("Background task", args.Exception);
            args.SetObserved();
        };

        base.OnStartup(e);

        try
        {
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
        catch (Exception ex)
        {
            StartupDiagnostics.Write("Application startup", ex);
            MessageBox.Show(
                $"Не удалось запустить X-Customizer.\n\n{ex.Message}\n\nОтчёт: {StartupDiagnostics.LogPath}",
                "X-Customizer — запуск не удался",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
            Shutdown(-1);
        }
    }
}
