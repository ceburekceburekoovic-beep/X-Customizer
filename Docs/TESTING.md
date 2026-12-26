# План ручного тестирования — X-Customizer 1.2.0

## Before testing
- Windows 11 x64.
- .NET 10 Desktop Runtime for the published framework-dependent build, or .NET 10 SDK for `dotnet run`.
- Use a normal desktop session with Windows Explorer running.

## Core application
- [ ] App starts with no settings file.
- [ ] App starts with an existing settings file.
- [ ] App starts if settings.json is invalid (falls back to defaults).
- [ ] Window pages open and no XAML binding errors appear.
- [ ] Theme selection updates the window palette.
- [ ] Profile selection updates particle and motion values.

## Wallpaper library
- [ ] First launch creates the eight 2560×1440 generated wallpapers.
- [ ] Existing built-in JPGs are copied without overwriting user edits.
- [ ] Multi-file import works.
- [ ] Category filtering works.
- [ ] Applying a still wallpaper changes the Windows wallpaper.
- [ ] Enabling motion creates a subtle camera pan/zoom layer behind desktop icons.
- [ ] Disabling motion restores the normal Windows wallpaper layer.
- [ ] Missing or moved image path does not crash the app.

## Desktop particles
- [ ] Enable/disable particles.
- [ ] Change density, speed, size, color and FPS.
- [ ] Particles do not intercept desktop icon clicks.
- [ ] Fullscreen foreground app pauses the animation timer.
- [ ] Settings persist after restarting the app.
- [ ] If WorkerW cannot be found, app shows a message and leaves the static wallpaper intact.

## Автосмена и переходы
- [ ] Включить автосмену с интервалом 5 минут и дождаться смены.
- [ ] Проверить режим «только избранное» с двумя и более избранными изображениями.
- [ ] При ручной смене обоев проверить плавный переход примерно за 0,9 секунды.
- [ ] Быстро переключить несколько изображений подряд и убедиться, что старый переход не возвращает предыдущую картинку.

## Несколько мониторов и восстановление
- [ ] Проверить слой на двух мониторах, расположенных слева/справа от основного.
- [ ] Проверить конфигурацию, где дополнительный монитор расположен выше основного.
- [ ] Изменить разрешение/масштабирование и убедиться, что слой занимает всю виртуальную область.
- [ ] Перевести ПК в сон и проверить восстановление эффектов после пробуждения.
- [ ] Заблокировать и разблокировать сеанс Windows.
- [ ] Перезапустить Проводник Windows и проверить повторное подключение WorkerW.

## Shutdown and recovery
- [ ] Closing X-Customizer removes its desktop layers.
- [ ] Restarting Explorer does not crash X-Customizer.
- [ ] Disable effects and restart app.
- [ ] Verify settings and user wallpapers remain in %LOCALAPPDATA%\X-Customizer.

## Known limitation
The Godot 3D scene is still a separate project and is not yet attached to the Windows desktop layer. Do not mark the 3D wallpaper feature as complete until that integration is tested.
