using System.IO;
using System.Text.Json;
using XCustomizer.Models;

namespace XCustomizer.Services;

public sealed class SettingsStore
{
    private readonly string _folder;

    public SettingsStore(string? folder = null)
    {
        _folder = folder ?? Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "X-Customizer");
    }

    private string FilePath => Path.Combine(_folder, "settings.json");

    public AppSettings Load()
    {
        if (!File.Exists(FilePath)) return new AppSettings();

        try
        {
            string json = File.ReadAllText(FilePath);
            var settings = JsonSerializer.Deserialize<AppSettings>(json) ?? new AppSettings();
            Normalize(settings);
            return settings;
        }
        catch (Exception ex)
        {
            StartupDiagnostics.Write("Settings recovery", ex);
            try
            {
                string backup = FilePath + ".corrupt-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");
                File.Move(FilePath, backup, overwrite: false);
            }
            catch (Exception backupError)
            {
                StartupDiagnostics.Write("Settings backup", backupError);
            }

            return new AppSettings();
        }
    }

    private static void Normalize(AppSettings settings)
    {
        string[] profiles = ["Баланс", "Максимум красоты", "Минимум нагрузки", "Игровой режим"];
        if (!profiles.Contains(settings.SelectedProfile, StringComparer.Ordinal))
            settings.SelectedProfile = "Баланс";

        if (!ThemeCatalog.All.Any(t => t.Name == settings.SelectedTheme))
            settings.SelectedTheme = ThemeCatalog.All[0].Name;

        settings.EffectsFpsLimit = settings.EffectsFpsLimit switch
        {
            15 or 30 or 45 or 60 => settings.EffectsFpsLimit,
            _ => 30
        };
        settings.AutoRotateIntervalMinutes = settings.AutoRotateIntervalMinutes switch
        {
            5 or 10 or 15 or 30 or 60 or 120 or 240 => settings.AutoRotateIntervalMinutes,
            _ => 30
        };
        settings.ParticleDensity = Math.Clamp(settings.ParticleDensity, 0, 100);
        settings.ParticleSpeed = Math.Clamp(settings.ParticleSpeed, 1, 100);
        settings.ParticleSize = Math.Clamp(settings.ParticleSize, 10, 100);
        settings.WallpaperMotionStrength = Math.Clamp(settings.WallpaperMotionStrength, 0, 100);
        settings.WallpaperMotionSpeed = Math.Clamp(settings.WallpaperMotionSpeed, 1, 100);

        if (settings.ParticleColor is not ("Auto" or "Crimson" or "Ice" or "White" or "Gold"))
            settings.ParticleColor = "Auto";
        if (settings.ParticleStyle is not ("Auto" or "Dust" or "Snow" or "Embers" or "Fireflies" or "Aurora"))
            settings.ParticleStyle = "Auto";
        if (settings.ThreeDSceneName is not ("Forest Road" or "Aurora Forest" or "Moonlit Ridge"))
            settings.ThreeDSceneName = "Forest Road";

        settings.FavoriteWallpapers ??= new List<string>();
        settings.FavoriteWallpapers = settings.FavoriteWallpapers
            .Where(path => !string.IsNullOrWhiteSpace(path))
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .Take(500)
            .ToList();

        settings.PreferenceCounts ??= new Dictionary<string, int>();
        settings.PreferenceCounts = settings.PreferenceCounts
            .Where(pair => !string.IsNullOrWhiteSpace(pair.Key) && pair.Value > 0)
            .OrderByDescending(pair => pair.Value)
            .Take(200)
            .ToDictionary(pair => pair.Key, pair => Math.Min(pair.Value, 1_000_000));
    }

    public void Save(AppSettings settings)
    {
        Directory.CreateDirectory(_folder);
        string temporaryPath = FilePath + ".tmp";
        var options = new JsonSerializerOptions { WriteIndented = true };
        File.WriteAllText(temporaryPath, JsonSerializer.Serialize(settings, options));
        File.Move(temporaryPath, FilePath, overwrite: true);
    }

    public string SettingsDirectory => _folder;
}
