using System;
using System.IO;
using System.Text;

namespace XCustomizer.Services;

internal static class StartupDiagnostics
{
    private static readonly string Folder = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "X-Customizer", "Logs");

    public static string LogPath => Path.Combine(Folder, "startup.log");

    public static void Write(string source, Exception exception)
    {
        try
        {
            Directory.CreateDirectory(Folder);
            var report = new StringBuilder()
                .AppendLine($"[{DateTimeOffset.Now:O}] {source}")
                .AppendLine($"OS: {Environment.OSVersion}")
                .AppendLine($".NET: {Environment.Version}")
                .AppendLine($"App: {AppContext.BaseDirectory}")
                .AppendLine(exception.ToString())
                .AppendLine(new string('-', 72))
                .ToString();
            File.AppendAllText(LogPath, report, Encoding.UTF8);
        }
        catch
        {
            // Diagnostics must never become another startup failure.
        }
    }
}
