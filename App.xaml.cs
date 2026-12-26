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
                    string settingsTestFolder = Path.Combine(Path.GetTempPath(), "X-Customizer-SelfTest-" + Guid.NewGuid().ToString("N"));
                    Directory.CreateDirectory(settingsTestFolder);
                    try
                    {
                        string settingsPath = Path.Combine(settingsTestFolder, "settings.json");
                        File.WriteAllText(settingsPath, "{ invalid json");
                        var testStore = new SettingsStore(settingsTestFolder);
                        var recovered = testStore.Load();
                        if (recovered.SelectedTheme != "Crimson Night")
                            throw new InvalidOperationException("Corrupted settings did not recover to safe defaults.");
                        if (!Directory.EnumerateFiles(settingsTestFolder, "settings.json.corrupt-*").Any())
                            throw new InvalidOperationException("Corrupted settings backup was not created.");

                        testStore.Save(new XCustomizer.Models.AppSettings
                        {
                            EffectsFpsLimit = 999,
                            ParticleDensity = 999,
                            ParticleSpeed = 0,
                            ParticleSize = 0,
                            WallpaperMotionStrength = -20,
                            WallpaperMotionSpeed = 999,
                            ParticleColor = "Invalid",
                            PreferenceCounts = new Dictionary<string, int> { ["bad"] = -4, ["valid"] = 3 }
                        });
                        var normalized = testStore.Load();
                        if (normalized.EffectsFpsLimit != 30 || normalized.ParticleDensity != 100
                            || normalized.ParticleSpeed != 1 || normalized.ParticleSize != 10
                            || normalized.WallpaperMotionStrength != 0 || normalized.WallpaperMotionSpeed != 100
                            || normalized.ParticleColor != "Auto"
                            || normalized.PreferenceCounts.Count != 1 || !normalized.PreferenceCounts.ContainsKey("valid"))
                            throw new InvalidOperationException("Settings normalization test failed.");
                    }
                    finally
                    {
                        try { Directory.Delete(settingsTestFolder, recursive: true); } catch { }
                    }

                    var wallpapers = new WallpaperLibrary().GetAll();
                    var bundledWallpapers = wallpapers.Where(w =>
                    {
                        string file = Path.GetFileName(w.Path);
                        return file.Length > 3 && char.IsDigit(file[0]) && char.IsDigit(file[1]) && file[2] == '_';
                    }).ToList();
                    if (bundledWallpapers.Count < 16)
                        throw new InvalidOperationException($"Expected 16 bundled wallpapers, found {bundledWallpapers.Count}.");

                    foreach (var wallpaper in wallpapers)
                    {
                        var mood = WallpaperMoodAnalyzer.Analyze(wallpaper.Path);
                        if (mood.ParticleStyle is not ("Snow" or "Embers" or "Aurora" or "Fireflies" or "Dust"))
                            throw new InvalidOperationException($"Mood analyzer returned an unknown style for {wallpaper.Name}.");

                        var bitmap = new BitmapImage();
                        bitmap.BeginInit();
                        bitmap.CacheOption = BitmapCacheOption.OnLoad;
                        bitmap.UriSource = new Uri(wallpaper.Path, UriKind.Absolute);
                        bitmap.EndInit();
                        bool isBundled = bundledWallpapers.Contains(wallpaper);
                        if (isBundled && (bitmap.PixelWidth < 2500 || bitmap.PixelHeight < 1400))
                            throw new InvalidDataException($"Bundled wallpaper must be high resolution (2560x1440): {wallpaper.Path}");
                        if (!isBundled && (bitmap.PixelWidth < 800 || bitmap.PixelHeight < 450))
                            throw new InvalidDataException($"Imported wallpaper is unexpectedly small: {wallpaper.Path}");
                    }

                    var sceneSmokeTest = new Desktop3DSceneWindow("Forest Road");
                    if (sceneSmokeTest.Content is null)
                        throw new InvalidOperationException("The procedural 3D scene did not build.");

                    var testWindow = new MainWindow();
                    testWindow.Show();
                    Dispatcher.CurrentDispatcher.Invoke(() => { }, DispatcherPriority.ApplicationIdle);
                    if (!testWindow.IsLoaded || !testWindow.IsVisible)
                        throw new InvalidOperationException("Main window did not finish loading.");
                    if (testWindow.StartupInitializationFailed)
                        throw new InvalidOperationException("Main window loaded with initialization errors.");
                    testWindow.Close();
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
