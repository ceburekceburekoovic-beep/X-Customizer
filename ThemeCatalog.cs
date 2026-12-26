namespace XCustomizer.Services;

public sealed record ThemePreset(string Name, string Description, string Accent, string Mood);

public static class ThemeCatalog
{
    public static IReadOnlyList<ThemePreset> All { get; } =
    [
        new("Crimson Night", "Тёмная основа с выразительным красным акцентом.", "#E04452", "Тёмная"),
        new("Arctic Blue", "Холодные синие оттенки и спокойный интерфейс.", "#55A8E8", "Холодная"),
        new("Emerald", "Глубокий зелёный акцент для сдержанного оформления.", "#36B887", "Природа"),
        new("Violet Pulse", "Фиолетовый акцент с футуристичным настроением.", "#A78BFA", "Неон"),
        new("Amber Dusk", "Тёплый янтарный цвет на тёмном фоне.", "#E6A23C", "Тёплая"),
        new("Monochrome", "Нейтральное оформление без яркого акцента.", "#A8B0BD", "Минимализм")
    ];
}
