# X-Customizer architecture

## Desktop application
The Windows UI remains a WPF application. Its responsibilities are settings, theme selection, wallpaper library, profiles, startup and the dock.

## 3D wallpaper engine
`Engine/Wallpaper3D` is a separate Godot project. It owns 3D rendering, camera paths, animated foliage, scene assets and quality presets.

## Integration boundary
The 3D engine must be packaged as a Windows export and hosted as a desktop child window behind desktop icons. A normal preview window is not a desktop wallpaper. The integration must also support pause-on-fullscreen, stop/restart, multi-monitor bounds and a low-power profile.

## Asset layout
- `Assets/Wallpapers`: still images.
- `Assets/Scenes`: shared 3D scene assets.
- `Engine/Wallpaper3D`: real-time scene project.
- `Docs`: architecture and implementation notes.
