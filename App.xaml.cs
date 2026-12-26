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
                            AutoRotateIntervalMinutes = 999,
                            ParticleDensity = 999,
                            ParticleSpeed = 0,
                            ParticleSize = 0,
                            WallpaperMotionStrength = -20,
                            WallpaperMotionSpeed = 999,
                            ParticleColor = "Invalid",
                            PreferenceCounts = new Dictionary<string, int> { ["bad"] = -4, ["valid"] = 3 }
                        });
                        var normalized = testStore.Load();
                        if (normalized.EffectsFpsLimit != 30 || normalized.AutoRotateIntervalMinutes != 30 || normalized.ParticleDensity != 100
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

                    string bundledDirectory = Path.Combine(AppContext.BaseDirectory, "Assets", "Wallpapers");
                    BuiltInWallpaperGenerator.EnsureGenerated(bundledDirectory);
                    var bundledFiles = Directory.EnumerateFiles(bundledDirectory)
                        .Where(path => Path.GetExtension(path).Equals(".jpg", StringComparison.OrdinalIgnoreCase)
                            || Path.GetExtension(path).Equals(".jpeg", StringComparison.OrdinalIgnoreCase))
                        .Where(path => Path.GetFileName(path).Length > 3 && char.IsDigit(Path.GetFileName(path)[0])
                            && char.IsDigit(Path.GetFileName(path)[1]) && Path.GetFileName(path)[2] == '_')
                        .ToList();
                    if (bundledFiles.Count < 24)
                        throw new InvalidOperationException($"Expected 24 bundled wallpaper files in {bundledDirectory}, found {bundledFiles.Count}.");

                    foreach (string wallpaperPath in bundledFiles)
                    {
                        var mood = WallpaperMoodAnalyzer.Analyze(wallpaperPath);
                        if (mood.ParticleStyle is not ("Snow" or "Embers" or "Aurora" or "Fireflies" or "Dust"))
                            throw new InvalidOperationException($"Mood analyzer returned an unknown style for {wallpaperPath}.");

                        var bitmap = new BitmapImage();
                        bitmap.BeginInit();
                        bitmap.CacheOption = BitmapCacheOption.OnLoad;
                        bitmap.UriSource = new Uri(wallpaperPath, UriKind.Absolute);
                        bitmap.EndInit();
                        if (bitmap.PixelWidth < 3800 || bitmap.PixelHeight < 2100)
                            throw new InvalidDataException($"Bundled wallpaper must be high resolution (3840x2160): {wallpaperPath}");
                    }

                    var wallpapers = new WallpaperLibrary().GetAll();
                    if (wallpapers.Count < bundledFiles.Count)
                        throw new InvalidOperationException($"Wallpaper library seeded {wallpapers.Count} items, expected at least {bundledFiles.Count}.");

                    foreach (string sceneName in new[] { "Forest Road", "Aurora Forest", "Moonlit Ridge" })
                    {
                        var sceneSmokeTest = new Desktop3DSceneWindow(sceneName);
                        if (sceneSmokeTest.Content is null)
                            throw new InvalidOperationException($"The procedural 3D scene did not build: {sceneName}.");
                    }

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
