using System.IO;

namespace XCustomizer.Services;

public sealed record WallpaperEntry(string Name, string Path, string Category);

public sealed class WallpaperLibrary
{
    private static readonly string[] Extensions = [".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff"];
    public string LibraryDirectory { get; } = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "X-Customizer", "Wallpapers");

    public IReadOnlyList<WallpaperEntry> GetAll()
    {
        Directory.CreateDirectory(LibraryDirectory);
        SeedBuiltInWallpapers();
        BuiltInWallpaperGenerator.EnsureGenerated(LibraryDirectory);
        return Directory.EnumerateFiles(LibraryDirectory)
            .Where(p => Extensions.Contains(Path.GetExtension(p), StringComparer.OrdinalIgnoreCase))
            .OrderBy(Path.GetFileName, StringComparer.CurrentCultureIgnoreCase)
            .Select(p => new WallpaperEntry(Path.GetFileNameWithoutExtension(p).Replace('_', ' '), p, GuessCategory(Path.GetFileName(p))))
            .ToList();
    }

    public WallpaperEntry Import(string sourcePath)
    {
        if (!File.Exists(sourcePath)) throw new FileNotFoundException("Исходное изображение не найдено.", sourcePath);
        if (!Extensions.Contains(Path.GetExtension(sourcePath), StringComparer.OrdinalIgnoreCase))
            throw new InvalidOperationException("Этот формат изображения не поддерживается.");

        Directory.CreateDirectory(LibraryDirectory);
        string name = Path.GetFileName(sourcePath);
        string destination = Path.Combine(LibraryDirectory, name);
        string baseName = Path.GetFileNameWithoutExtension(name);
        string extension = Path.GetExtension(name);
        int suffix = 2;
        while (File.Exists(destination))
            destination = Path.Combine(LibraryDirectory, $"{baseName} ({suffix++}){extension}");
        File.Copy(sourcePath, destination);
        return new WallpaperEntry(Path.GetFileNameWithoutExtension(destination).Replace('_', ' '), destination, GuessCategory(destination));
    }

    private void SeedBuiltInWallpapers()
    {
        // Built-in images are copied once to the user's library. The user can then
        // manage them exactly like imported images; application updates do not overwrite edits.
        // Accept both Assets/Wallpapers and the flat layout used by GitHub web uploads.
        string[] candidates = [Path.Combine(AppContext.BaseDirectory, "Assets", "Wallpapers"), AppContext.BaseDirectory];
        Directory.CreateDirectory(LibraryDirectory);
        foreach (string folder in candidates.Where(Directory.Exists))
        {
            foreach (string source in Directory.EnumerateFiles(folder)
                .Where(p => Extensions.Contains(Path.GetExtension(p), StringComparer.OrdinalIgnoreCase)))
            {
                string destination = Path.Combine(LibraryDirectory, Path.GetFileName(source));
                if (!File.Exists(destination)) File.Copy(source, destination);
            }
        }
    }

    private static string GuessCategory(string fileName)
    {
        string n = fileName.ToLowerInvariant();
        if (new[] { "winter", "snow", "aurora", "зим", "снег" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Зима";
        if (new[] { "autumn", "fall", "amber", "осень", "лист" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Осень";
        if (new[] { "spring", "sakura", "весн", "сакур" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Весна";
        if (new[] { "summer", "лето", "beach", "море" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Лето и природа";
        if (new[] { "space", "cosmic", "космос", "planet", "star" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Космос";
        if (new[] { "cyber", "neon", "кибер" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Cyberpunk";
        if (new[] { "mountain", "moonlit", "горы", "peak" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Горы";
        if (new[] { "ocean", "море", "tide" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Океан";
        if (new[] { "forest", "pine", "лес", "emerald" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Лес";
        if (new[] { "minimal", "минимал" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Минимализм";
        if (new[] { "fantasy", "фэнтези" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Dark Fantasy";
        if (new[] { "abstract", "абстракт" }.Any(token => n.Contains(token, StringComparison.Ordinal))) return "Абстракция";
        return "Без категории";
    }
}
