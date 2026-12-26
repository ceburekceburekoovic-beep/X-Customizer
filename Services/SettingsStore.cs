using System.IO;
using System.Text.Json;
using XCustomizer.Models;

namespace XCustomizer.Services;

public sealed class SettingsStore
{
    private readonly string _folder = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "X-Customizer");
    private string FilePath => Path.Combine(_folder, "settings.json");

    public AppSettings Load()
    {
        try
        {
            if (!File.Exists(FilePath)) return new AppSettings();
            var json = File.ReadAllText(FilePath);
            return JsonSerializer.Deserialize<AppSettings>(json) ?? new AppSettings();
        }
        catch
        {
            // Corrupt settings must not prevent the application from starting.
            return new AppSettings();
        }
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
