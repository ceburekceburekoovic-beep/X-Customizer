# X-Customizer Alpha 0.5.0

Windows 11 customization app built with WPF and .NET 10. This is an alpha release, not a replacement for the Windows shell.

## Run

1. Extract the complete ZIP archive into a normal folder.
2. Install the **.NET 10 SDK x64**.
3. Double-click **Start-X-Customizer.bat**.
4. The first launch restores packages and builds the app. Wait for the app window.

The launcher automatically uses the project file in its own folder. Do not run dotnet from the Downloads\Compressed parent folder.

If startup fails, the console stays open and displays the error. The launcher files use ASCII-only text to avoid Windows command-prompt encoding problems.

## Implemented
- Built-in wallpaper library, image import and applying a selected wallpaper.
- Six interface color themes and four performance presets.
- Separate app dock for launching common Windows applications.
- Separate particle preview window.
- Separate wallpaper motion preview window (not animated desktop wallpaper).
- Local JSON settings and current-user startup option.

## Not implemented yet
- Desktop particle overlay or live animated desktop wallpapers.
- Replacing the Windows taskbar or shell.
- Full system-window theming.
- Full theme-pack editor and updater.

The app does not disable Windows Defender, Windows Update or critical system services.

## Requirements
- Windows 11 x64.
- .NET 10 SDK x64 for source launch and builds.
