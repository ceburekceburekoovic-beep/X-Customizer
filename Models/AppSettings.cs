namespace XCustomizer.Models;

public sealed class AppSettings
{
    public string SelectedProfile { get; set; } = "Баланс";
    public string SelectedTheme { get; set; } = "Crimson Night";
    public string AccentColor { get; set; } = "#E04452";
    public string? LastWallpaperPath { get; set; }
    public bool AdaptiveEnabled { get; set; }
    public bool StartupEnabled { get; set; }
    public bool AutoRotateWallpapers { get; set; }
    public int AutoRotateIntervalMinutes { get; set; } = 30;
    public bool RotateFavoritesOnly { get; set; }
    public DateTimeOffset? LastAutoRotateUtc { get; set; }
    public bool DockEnabled { get; set; }
    public bool LearnFromChoices { get; set; } = true;
    public bool AutoApplySuggestions { get; set; }
    public int EffectsFpsLimit { get; set; } = 30;
    public int ParticleDensity { get; set; } = 20;
    public int ParticleSpeed { get; set; } = 35;
    public int ParticleSize { get; set; } = 45;
    public string ParticleColor { get; set; } = "Auto";
    public string ParticleStyle { get; set; } = "Auto";
    public bool DesktopParticlesEnabled { get; set; }
    public bool WallpaperMotionEnabled { get; set; }
    public bool ThreeDSceneEnabled { get; set; }
    public string ThreeDSceneName { get; set; } = "Forest Road";
    public int WallpaperMotionStrength { get; set; } = 60;
    public int WallpaperMotionSpeed { get; set; } = 42;
    public bool PauseEffectsInFullscreen { get; set; } = true;
    public List<string> FavoriteWallpapers { get; set; } = new();
    public Dictionary<string, int> PreferenceCounts { get; set; } = new();
}
