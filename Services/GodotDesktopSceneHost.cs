using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;

namespace XCustomizer.Services;

/// <summary>
/// Owns the Godot process used for the real 3D desktop layer.
/// The renderer is kept out of the WPF UI process so a renderer crash cannot close settings.
/// </summary>
internal sealed class GodotDesktopSceneHost : IDisposable
{
    private const string GodotExecutable = "Godot_v4.4.1-stable_win64.exe";
    private Process? _process;
    private IntPtr _windowHandle;

    public bool IsRunning => _process is { HasExited: false } && _windowHandle != IntPtr.Zero;

    public static void ValidateBundle()
    {
        string root = AppContext.BaseDirectory;
        string executable = Path.Combine(root, "Engine", "Godot", GodotExecutable);
        string project = Path.Combine(root, "Engine", "Wallpaper3D", "project.godot");
        string scene = Path.Combine(root, "Engine", "Wallpaper3D", "Scenes", "Main.tscn");
        string script = Path.Combine(root, "Engine", "Wallpaper3D", "Scripts", "ProceduralLandscape.gd");
        foreach (string required in new[] { executable, project, scene, script })
            if (!File.Exists(required))
                throw new FileNotFoundException("Не найден обязательный компонент 3D-движка.", required);
    }

    public async Task StartAsync(string sceneName)
    {
        Stop();

        string root = AppContext.BaseDirectory;
        string executable = Path.Combine(root, "Engine", "Godot", GodotExecutable);
        string project = Path.Combine(root, "Engine", "Wallpaper3D");
        if (!File.Exists(executable))
            throw new FileNotFoundException("Не найден встроенный 3D-движок Godot.", executable);
        if (!File.Exists(Path.Combine(project, "project.godot")))
            throw new DirectoryNotFoundException("Не найден проект 3D-сцен X-Customizer: " + project);

        var start = new ProcessStartInfo
        {
            FileName = executable,
            WorkingDirectory = project,
            UseShellExecute = false,
            CreateNoWindow = true
        };
        start.ArgumentList.Add("--path");
        start.ArgumentList.Add(project);
        start.ArgumentList.Add("--windowed");
        start.ArgumentList.Add("--resolution");
        start.ArgumentList.Add("1280x720");
        start.ArgumentList.Add("--position");
        start.ArgumentList.Add("0,0");
        start.ArgumentList.Add("--rendering-method");
        start.ArgumentList.Add("gl_compatibility");
        start.ArgumentList.Add("--audio-driver");
        start.ArgumentList.Add("Dummy");
        start.ArgumentList.Add("--");
        start.ArgumentList.Add(sceneName);

        _process = Process.Start(start) ?? throw new InvalidOperationException("Windows не смогла запустить процесс Godot.");
        Process process = _process;

        IntPtr handle = await Task.Run(() =>
        {
            var timeout = Stopwatch.StartNew();
            while (timeout.Elapsed < TimeSpan.FromSeconds(18))
            {
                if (process.HasExited)
                    throw new InvalidOperationException($"Godot завершился до создания окна (код {process.ExitCode}).");
                process.Refresh();
                IntPtr candidate = process.MainWindowHandle;
                if (candidate != IntPtr.Zero)
                    return candidate;
                Thread.Sleep(100);
            }
            throw new TimeoutException("Godot не создал окно 3D-сцены за 18 секунд.");
        });

        if (!DesktopLayerHost.AttachHandle(handle, aboveOtherLayers: false, out string error))
            throw new InvalidOperationException("Не удалось встроить 3D-сцену в рабочий стол: " + error);

        _windowHandle = handle;
    }

    public bool EnsureAttached(out string error)
    {
        if (_process is null || _process.HasExited)
        {
            error = "Процесс 3D-движка остановлен.";
            return false;
        }
        return DesktopLayerHost.EnsureAttached(_windowHandle, aboveOtherLayers: false, out error);
    }

    public void Stop()
    {
        _windowHandle = IntPtr.Zero;
        Process? process = _process;
        _process = null;
        if (process is null) return;
        try
        {
            if (!process.HasExited)
                process.Kill(entireProcessTree: true);
        }
        catch (InvalidOperationException) { }
        catch (System.ComponentModel.Win32Exception) { }
        finally { process.Dispose(); }
    }

    public void Dispose() => Stop();
}
