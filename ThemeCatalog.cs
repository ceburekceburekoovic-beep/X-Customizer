namespace XCustomizer.Services;

public sealed record ThemePreset(
    string Name, string Description, string Accent, string Mood,
    string Background, string Sidebar, string Panel, string PanelLight,
    string Card, string Text, string Muted, string Border);

public static class ThemeCatalog
{
    public static IReadOnlyList<ThemePreset> All { get; } =
    [
        new("Crimson Night", "Графитовая основа с красным свечением.", "#E85B68", "Тёмная", "#0B0D13", "#090B10", "#121722", "#1A2230", "#171D28", "#F4F5F8", "#9AA5B5", "#303A4B"),
        new("Arctic Blue", "Холодная синяя палитра с ледяными акцентами.", "#65B9F2", "Холодная", "#09121B", "#07101A", "#111E2B", "#1A2B3C", "#152536", "#EFF7FF", "#91A9BC", "#29445B"),
        new("Emerald", "Глубокие зелёные оттенки.", "#43C99A", "Природа", "#091510", "#07110C", "#102019", "#193126", "#152820", "#F0FAF4", "#91AA9B", "#294637"),
        new("Violet Pulse", "Фиолетовая ночная палитра.", "#B69CFF", "Неон", "#100D19", "#0C0914", "#191429", "#261D3A", "#20182F", "#F6F1FF", "#A69AB9", "#3B2E55"),
        new("Amber Dusk", "Тёплый янтарный свет на графитовой основе.", "#F0B45C", "Тёплая", "#17110B", "#120D08", "#21180F", "#302317", "#281E13", "#FFF7EC", "#B6A28A", "#4A3825"),
        new("Monochrome", "Нейтральное минималистичное оформление.", "#B9C1CD", "Минимализм", "#101216", "#0B0D10", "#191C22", "#242932", "#20242B", "#F3F4F6", "#A1A7B1", "#3A404A")
    ];
}
