# X-Customizer 3D Wallpaper Engine — prototype

This folder contains the first real-time 3D scene prototype, built with Godot 4 and GDScript.

## Current prototype
- Procedural mountain silhouettes and a forest road.
- Low-poly trees with gently swaying crowns.
- Slow forward camera movement that loops.
- Compatibility renderer, simple materials, no real-time shadows by default.

## Run the scene
1. Install Godot 4.4 or newer.
2. Open this folder as a Godot project (select `project.godot`).
3. Press F6 or F5 to run the scene.

## Important status
This is a **3D scene prototype**, not yet a Windows desktop wallpaper. The WPF app does not currently launch or attach this renderer behind desktop icons. That requires the next integration stage: a Windows desktop host, process lifecycle, pause-on-fullscreen handling, and a packaged Godot export.

The first scene uses primitive meshes intentionally. Replace them with optimized GLB assets and proper foliage/terrain meshes after the desktop host and performance budget are verified on the target PC.
