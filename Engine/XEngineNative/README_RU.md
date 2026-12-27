# X-Engine Native Lab — первый прототип

Это независимый экспериментальный рендерер на чистом Win32 + Direct3D 11. Он не подключён к X-Customizer и не меняет системную оболочку.

## Что уже реализовано в прототипе

- Создание отдельного Win32-окна.
- Создание D3D11 device и DXGI swap chain.
- Запрос feature levels 11.1, 11.0, 10.1 и 10.0.
- Резервный WARP backend, если аппаратное создание устройства не удалось.
- Определение имени DXGI-адаптера и feature level в заголовке окна.
- Компиляция HLSL при запуске.
- Полноэкранный shader pass с процедурным фоном и анимированными частицами.
- Обработка изменения размера окна.

## Сборка

Нужны Visual Studio 2022 Build Tools или Visual Studio с workload **Desktop development with C++**, Windows 10/11 SDK и CMake.

Из корня репозитория:

```powershell
cmake -S Engine/XEngineNative -B build/XEngineNative -A x64
cmake --build build/XEngineNative --config Release
./build/XEngineNative/Release/XEngineLab.exe
```

## Важные ограничения

- Это первый renderer spike, а не готовый движок и не desktop wallpaper host.
- Сейчас используется один fullscreen pixel shader; нет загрузчика текстур/моделей, редактора сцен, 3D-геометрии, аудио и XDL.
- В заголовке окна раз в секунду обновляется диагностическая строка: FPS, средний frametime, CPU процесса, RAM процесса и локальная VRAM (текущая занятость/бюджет DXGI, если драйвер предоставляет данные).
- WARP — программный fallback, не показатель производительности видеокарты.
- CPU/RAM относятся только к процессу X-Engine. VRAM — бюджет локальной видеопамяти DXGI, это не процент загрузки GPU.
- FPS и frametime сейчас усредняются за окно примерно в одну секунду; это не 1% low и не GPU render time.
- Реальную совместимость и скорость нужно проверить на физической GT 740.
- Следующий шаг — диагностический отчёт DXGI/D3D11, счётчик frametime и отдельный XDL parser для описания сцен и эффектов.
