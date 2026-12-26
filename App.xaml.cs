using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Media.Imaging;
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

            if (e.Args.Contains("--self-test", StringComparer.OrdinalIgnoreCase))
            {
                string reportPath = Path.Combine(AppContext.BaseDirectory, "self-test-result.txt");
                try
                {
                    var wallpapers = new WallpaperLibrary().GetAll();
                    if (wallpapers.Count < 8)
                        throw new InvalidOperationException($"Expected at least 8 bundled wallpapers, found {wallpapers.Count}.");

                    foreach (var wallpaper in wallpapers)
                    {
                        var bitmap = new BitmapImage();
                        bitmap.BeginInit();
                        bitmap.CacheOption = BitmapCacheOption.OnLoad;
                        bitmap.UriSource = new Uri(wallpaper.Path, UriKind.Absolute);
                        bitmap.EndInit();
                        if (bitmap.PixelWidth < 1000 || bitmap.PixelHeight < 600)
                            throw new InvalidDataException($"Wallpaper has unexpected dimensions: {wallpaper.Path}");
                    }

                    _ = new MainWindow();
                    File.WriteAllText(reportPath, "PASS");
                    Shutdown(0);
                }
                catch (Exception ex)
                {
                    StartupDiagnostics.Write("Automated self-test", ex);
                    File.WriteAllText(reportPath, ex.ToString());
                    Shutdown(1);
                }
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
