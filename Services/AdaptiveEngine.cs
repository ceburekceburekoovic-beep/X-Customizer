using XCustomizer.Models;

namespace XCustomizer.Services;

/// <summary>
/// Lightweight preference learner. It stores only local choice counters:
/// no network calls, background polling, or machine-wide activity tracking.
/// </summary>
public sealed class AdaptiveEngine
{
    public void RecordChoice(AppSettings settings, string choice)
    {
        if (!settings.AdaptiveEnabled || !settings.LearnFromChoices || string.IsNullOrWhiteSpace(choice)) return;

        settings.PreferenceCounts.TryGetValue(choice, out int count);
        settings.PreferenceCounts[choice] = count + 1;
    }

    public string? GetMostFrequentChoice(AppSettings settings)
    {
        return settings.PreferenceCounts
            .OrderByDescending(pair => pair.Value)
            .Select(pair => pair.Key)
            .FirstOrDefault();
    }

    public void ClearHistory(AppSettings settings) => settings.PreferenceCounts.Clear();
}
