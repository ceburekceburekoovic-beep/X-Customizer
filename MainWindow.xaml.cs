using System.Diagnostics;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Microsoft.Win32;
using XCustomizer.Models;
using XCustomizer.Services;

namespace XCustomizer;

public partial class MainWindow : Window
{
    private readonly SettingsStore _store = new();
    private readonly WallpaperService _wallpaper = new();
    private readonly StartupService _startup = new();
    private readonly AdaptiveEngine _adaptive = new();
    private readonly WallpaperLibrary _library = new();
    private AppSettings _settings = new();
    private bool _loading;
    private readonly Dictionary<string, Grid> _pages = new();
    private ParticlePreviewWindow? _particlePreview;
    private DesktopParticlesWindow? _desktopParticles;
    private DesktopWallpaperWindow? _desktopWallpaper;
    private Desktop3DSceneWindow? _desktop3DScene;
    private string? _desktopWallpaperPath;
    public bool StartupInitializationFailed { get; private set; }
    private readonly System.Windows.Threading.DispatcherTimer _saveTimer = new()
    {
        Interval = TimeSpan.FromMilliseconds(400)
    };
    private readonly System.Windows.Threading.DispatcherTimer _rotationTimer = new()
    {
        Interval = TimeSpan.FromSeconds(15)
    };
    private readonly System.Windows.Threading.DispatcherTimer _desktopRecoveryTimer = new()
    {
        Interval = TimeSpan.FromSeconds(10)
    };
    private bool _desktopRecoveryQueued;

    public MainWindow()
    {
        // XAML can raise Slider.ValueChanged while controls are still being created.
        // Suppress settings handlers until every named control has been initialized.
        _loading = true;
        InitializeComponent();
        _saveTimer.Tick += (_, _) => SaveSettingsNow();
        _rotationTimer.Tick += (_, _) => CheckWallpaperRotation();
        _desktopRecoveryTimer.Tick += (_, _) => CheckDesktopLayerHealth();
        SystemEvents.DisplaySettingsChanged += SystemEvents_DisplaySettingsChanged;
        SystemEvents.PowerModeChanged += SystemEvents_PowerModeChanged;
        SystemEvents.SessionSwitch += SystemEvents_SessionSwitch;
        _desktopRecoveryTimer.Start();
        _pages["Dashboard"] = DashboardPage; _pages["Wallpapers"] = WallpapersPage;
        _pages["Themes"] = ThemesPage; _pages["Effects"] = EffectsPage;
        _pages["Interface"] = InterfacePage;
        _pages["Adaptive"] = AdaptivePage; _pages["Performance"] = PerformancePage;
        _pages["Settings"] = SettingsPage;
        ThemeList.ItemsSource = ThemeCatalog.All;
        _loading = false;
    }

    private void Window_Loaded(object sender, RoutedEventArgs e)
    {
        _loading = true;
        try
        {
        _settings = _store.Load();
        DashboardProfileText.Text = _settings.SelectedProfile;
        DashboardThemeText.Text = _settings.SelectedTheme;
        SetProfileSelection(_settings.SelectedProfile);
        SetComboSelection(FpsCombo, _settings.EffectsFpsLimit.ToString());
        DensitySlider.Value = Math.Clamp(_settings.ParticleDensity, 0, 100);
        DensityText.Text = DensitySlider.Value.ToString("0");
        PauseFullscreenCheck.IsChecked = _settings.PauseEffectsInFullscreen;
        DesktopParticlesCheck.IsChecked = _settings.DesktopParticlesEnabled;
        ParticleSpeedSlider.Value = Math.Clamp(_settings.ParticleSpeed, 1, 100);
        ParticleSizeSlider.Value = Math.Clamp(_settings.ParticleSize, 10, 100);
        SetComboSelection(ParticleColorCombo, _settings.ParticleColor);
        SetComboSelection(ParticleStyleCombo, _settings.ParticleStyle);
        SetComboSelection(Scene3DCombo, _settings.ThreeDSceneName);
        WallpaperMotionCheck.IsChecked = _settings.WallpaperMotionEnabled;
        MotionStrengthSlider.Value = Math.Clamp(_settings.WallpaperMotionStrength, 0, 100);
        MotionSpeedSlider.Value = Math.Clamp(_settings.WallpaperMotionSpeed, 1, 100);
        AdaptiveCheck.IsChecked = _settings.AdaptiveEnabled;
        LearnCheck.IsChecked = _settings.LearnFromChoices;
        AutoApplyCheck.IsChecked = _settings.AutoApplySuggestions;
        LearnCheck.IsEnabled = _settings.AdaptiveEnabled;
        AutoApplyCheck.IsEnabled = _settings.AdaptiveEnabled;
        MoodRecommendationText.Text = "Последняя рекомендация появится после выбора обоев.";
        AutoRotateCheck.IsChecked = _settings.AutoRotateWallpapers;
        SetComboSelectionByTag(AutoRotateIntervalCombo, _settings.AutoRotateIntervalMinutes.ToString());
        RotateFavoritesCheck.IsChecked = _settings.RotateFavoritesOnly;
        AutoRotateStatusText.Text = _settings.AutoRotateWallpapers
            ? $"Автосмена включена · интервал {_settings.AutoRotateIntervalMinutes} мин."
            : "Автоматизация выключена.";
        StartupCheck.IsChecked = SafeReadStartup();
        ApplyTheme(_settings.SelectedTheme);
        ReloadWallpaperLibrary();
        UpdateAdaptiveSummary();
        UpdateProfileDescription();
        if (Environment.GetCommandLineArgs().Contains("--minimized")) WindowState = WindowState.Minimized;
        _loading = false;
        if (_settings.AutoRotateWallpapers)
        {
            _settings.LastAutoRotateUtc ??= DateTimeOffset.UtcNow;
            _rotationTimer.Start();
        }
        if (_settings.DesktopParticlesEnabled) StartDesktopParticles();
        if (_settings.ThreeDSceneEnabled) StartDesktop3DScene(_settings.ThreeDSceneName);
        else if (_settings.WallpaperMotionEnabled && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath) && File.Exists(_settings.LastWallpaperPath)) StartDesktopWallpaper(_settings.LastWallpaperPath);
        }
        catch (Exception ex)
        {
            _loading = false;
            StartupInitializationFailed = true;
            StartupDiagnostics.Write("Main window initialization", ex);
            bool selfTest = Environment.GetCommandLineArgs().Contains("--self-test", StringComparer.OrdinalIgnoreCase);
            if (!selfTest)
                MessageBox.Show(this, $"Не удалось полностью загрузить настройки. Приложение продолжит работу с ограниченными функциями.\n\n{ex.Message}\n\nОтчёт: {StartupDiagnostics.LogPath}", "Ошибка инициализации", MessageBoxButton.OK, MessageBoxImage.Warning);
            SetStatus("Ошибка загрузки. Подробности записаны в startup.log.");
        }
    }


    private void SystemEvents_DisplaySettingsChanged(object? sender, EventArgs e)
        => QueueDesktopLayerRecovery("изменение конфигурации экранов");

    private void SystemEvents_PowerModeChanged(object? sender, PowerModeChangedEventArgs e)
    {
        if (e.Mode == PowerModes.Resume)
            QueueDesktopLayerRecovery("возобновление работы после сна");
    }

    private void SystemEvents_SessionSwitch(object? sender, SessionSwitchEventArgs e)
    {
        if (e.Reason == SessionSwitchReason.SessionUnlock)
            QueueDesktopLayerRecovery("разблокировка сеанса");
    }

    private void QueueDesktopLayerRecovery(string reason)
    {
        // SystemEvents callbacks may arrive on a worker thread; all WPF state
        // and window operations must be marshalled to the UI dispatcher first.
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => QueueDesktopLayerRecovery(reason),
                System.Windows.Threading.DispatcherPriority.Normal);
            return;
        }
        if (_desktopRecoveryQueued || !IsLoaded) return;
        _desktopRecoveryQueued = true;
        Dispatcher.BeginInvoke(() =>
        {
            try
            {
                if (_settings.ThreeDSceneEnabled)
                    StartDesktop3DScene(_settings.ThreeDSceneName);
                else if (_settings.WallpaperMotionEnabled
                    && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath)
                    && File.Exists(_settings.LastWallpaperPath))
                    StartDesktopWallpaper(_settings.LastWallpaperPath);

                if (_settings.DesktopParticlesEnabled)
                {
                    StopDesktopParticles();
                    StartDesktopParticles();
                }

                StartupDiagnostics.Write("Desktop layer recovery",
                    new InvalidOperationException("Слои восстановлены после системного события: " + reason));
            }
            catch (Exception ex)
            {
                StartupDiagnostics.Write("Desktop layer recovery", ex);
                SetStatus("Не удалось восстановить фоновые эффекты. Подробности записаны в startup.log.");
            }
            finally { _desktopRecoveryQueued = false; }
        }, System.Windows.Threading.DispatcherPriority.ApplicationIdle);
    }

    private void CheckDesktopLayerHealth()
    {
        try
        {
            if (_desktopWallpaper is not null
                && !DesktopLayerHost.EnsureAttached(_desktopWallpaper, aboveOtherLayers: false, out string wallpaperError))
                SetStatus("Слой обоев ожидает восстановления: " + wallpaperError);
            if (_desktop3DScene is not null
                && !DesktopLayerHost.EnsureAttached(_desktop3DScene, aboveOtherLayers: false, out string sceneError))
                SetStatus("3D-слой ожидает восстановления: " + sceneError);
            if (_desktopParticles is not null
                && !DesktopLayerHost.EnsureAttached(_desktopParticles, aboveOtherLayers: true, out string particlesError))
                SetStatus("Слой частиц ожидает восстановления: " + particlesError);
        }
        catch (Exception ex) { StartupDiagnostics.Write("Desktop layer health check", ex); }
    }

    private bool SafeReadStartup() { try { return _startup.IsEnabled(); } catch { return false; } }
    private static void SetComboSelectionByContent(ComboBox combo, string value)
    {
        foreach (ComboBoxItem item in combo.Items)
            if (string.Equals(item.Content?.ToString(), value, StringComparison.Ordinal)) { combo.SelectedItem = item; return; }
        combo.SelectedIndex = 0;
    }
    private static void SetComboSelection(ComboBox combo, string tag)
    {
        foreach (ComboBoxItem item in combo.Items)
            if (string.Equals(item.Tag?.ToString(), tag, StringComparison.Ordinal)) { combo.SelectedItem = item; return; }
        combo.SelectedIndex = 1;
    }
    private static void SetComboSelectionByTag(ComboBox combo, string tag)
    {
        foreach (ComboBoxItem item in combo.Items)
            if (string.Equals(item.Tag?.ToString(), tag, StringComparison.Ordinal)) { combo.SelectedItem = item; return; }
        combo.SelectedIndex = 3;
    }
    private void SetProfileSelection(string profile)
    {
        foreach (ComboBoxItem item in ProfileCombo.Items)
            if (string.Equals(item.Content?.ToString(), profile, StringComparison.Ordinal)) { ProfileCombo.SelectedItem = item; return; }
        ProfileCombo.SelectedIndex = 1;
    }
    private void Nav_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button { Tag: string pageName }) ShowPage(pageName);
    }
    private void ShowPage(string pageName)
    {
        foreach (Grid page in _pages.Values) page.Visibility = Visibility.Collapsed;
        if (_pages.TryGetValue(pageName, out Grid? selected)) selected.Visibility = Visibility.Visible;
    }
    private void OpenThemes_Click(object sender, RoutedEventArgs e) => ShowPage("Themes");

    private void ImportWallpaper_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog { Title = "Добавить изображения в библиотеку", Filter = "Изображения|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff", Multiselect = true, CheckFileExists = true };
        if (dialog.ShowDialog(this) != true) return;
        int added = 0;
        try
        {
            foreach (string file in dialog.FileNames) { _library.Import(file); added++; }
            ReloadWallpaperLibrary();
            SetStatus($"Добавлено изображений: {added}.");
        }
        catch (Exception ex) { ShowError("Ошибка импорта", ex.Message); }
    }
    private void ReloadWallpaperLibrary()
    {
        string? selectedCategory = (CategoryFilter.SelectedItem as ComboBoxItem)?.Content?.ToString();
        var all = _library.GetAll();
        string query = WallpaperSearchBox?.Text?.Trim() ?? string.Empty;
        WallpaperList.ItemsSource = all
            .Where(w => string.IsNullOrWhiteSpace(selectedCategory) || selectedCategory == "Все категории" || w.Category == selectedCategory)
            .Where(w => string.IsNullOrWhiteSpace(query)
                || w.Name.Contains(query, StringComparison.CurrentCultureIgnoreCase)
                || w.Category.Contains(query, StringComparison.CurrentCultureIgnoreCase))
            .Where(w => FavoritesOnlyCheck.IsChecked != true
                || _settings.FavoriteWallpapers.Contains(Path.GetFullPath(w.Path), StringComparer.OrdinalIgnoreCase))
            .ToList();
        DashboardWallpaperCount.Text = all.Count.ToString();
    }
    private void CategoryFilter_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (!_loading && WallpaperList is not null) ReloadWallpaperLibrary();
    }

    private void FavoritesFilter_Changed(object sender, RoutedEventArgs e)
    {
        if (!_loading && WallpaperList is not null) ReloadWallpaperLibrary();
    }

    private void WallpaperSearch_Changed(object sender, TextChangedEventArgs e)
    {
        if (!_loading && WallpaperList is not null) ReloadWallpaperLibrary();
    }
    private void WallpaperList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (WallpaperList.SelectedItem is WallpaperEntry item) WallpaperPathText.Text = item.Path;
    }

    private void ToggleFavorite_Click(object sender, RoutedEventArgs e)
    {
        if (WallpaperList.SelectedItem is not WallpaperEntry item)
        {
            SetStatus("Сначала выбери обои.");
            return;
        }

        string path = Path.GetFullPath(item.Path);
        int existing = _settings.FavoriteWallpapers.FindIndex(p => string.Equals(p, path, StringComparison.OrdinalIgnoreCase));
        if (existing >= 0)
        {
            _settings.FavoriteWallpapers.RemoveAt(existing);
            SetStatus($"Убрано из избранного: {item.Name}.");
        }
        else
        {
            _settings.FavoriteWallpapers.Add(path);
            SetStatus($"Добавлено в избранное: {item.Name}.");
        }
        SaveSettings();
        ReloadWallpaperLibrary();
    }

    private void RandomWallpaper_Click(object sender, RoutedEventArgs e)
    {
        var choices = WallpaperList.Items.Cast<WallpaperEntry>().ToList();
        if (choices.Count == 0)
        {
            SetStatus("В текущем фильтре нет обоев.");
            return;
        }
        WallpaperList.SelectedItem = choices[Random.Shared.Next(choices.Count)];
        ApplySelectedWallpaper_Click(sender, e);
    }
    private void ApplySelectedWallpaper_Click(object sender, RoutedEventArgs e)
    {
        if (WallpaperList.SelectedItem is not WallpaperEntry item) { SetStatus("Сначала выбери изображение в библиотеке."); return; }
        try
        {
            _wallpaper.SetWallpaper(item.Path);
            WallpaperMood mood = WallpaperMoodAnalyzer.Analyze(item.Path);
            MoodRecommendationText.Text = $"{mood.MoodName} · рекомендуемая тема: {mood.RecommendedTheme} · частицы: {mood.ParticleStyle}.";
            if (_settings.AdaptiveEnabled && _settings.AutoApplySuggestions)
            {
                _settings.SelectedTheme = mood.RecommendedTheme;
                ThemePreset recommended = ThemeCatalog.All.FirstOrDefault(t => t.Name == mood.RecommendedTheme) ?? ThemeCatalog.All[0];
                _settings.AccentColor = recommended.Accent;
                ApplyTheme(recommended.Name);
                DashboardThemeText.Text = recommended.Name;
                _adaptive.RecordChoice(_settings, "Тема: " + recommended.Name);
            }
            if (_settings.ThreeDSceneEnabled)
            {
                _settings.ThreeDSceneEnabled = false;
                StopDesktop3DScene();
            }
            _settings.LastWallpaperPath = item.Path;
            if (_settings.WallpaperMotionEnabled) StartDesktopWallpaper(item.Path);
            else StopDesktopWallpaper();
            _desktopParticles?.UpdateSettings(_settings.ParticleDensity, _settings.EffectsFpsLimit, _settings.ParticleSpeed, _settings.ParticleSize, _settings.ParticleColor, _settings.PauseEffectsInFullscreen, item.Path, _settings.ParticleStyle);
            _adaptive.RecordChoice(_settings, "Обои: " + item.Category);
            SaveSettings();
            SetStatus("Обои применены.");
        }
        catch (Exception ex) { ShowError("Не удалось применить обои", ex.Message); }
    }
    private void ApplyTheme_Click(object sender, RoutedEventArgs e)
    {
        if (sender is not Button { Tag: string name }) return;
        ThemePreset? theme = ThemeCatalog.All.FirstOrDefault(t => t.Name == name);
        if (theme is null) return;
        _settings.SelectedTheme = theme.Name;
        _settings.AccentColor = theme.Accent;
        ApplyTheme(theme.Name);
        _adaptive.RecordChoice(_settings, "Тема: " + theme.Name);
        SaveSettings();
        DashboardThemeText.Text = theme.Name;
        SetStatus($"Тема {theme.Name} применена к интерфейсу X-Customizer.");
    }
    private void ApplyTheme(string name)
    {
        ThemePreset theme = ThemeCatalog.All.FirstOrDefault(t => t.Name == name) ?? ThemeCatalog.All[0];
        var resources = Application.Current.Resources;
        resources["AccentBrush"] = MakeBrush(theme.Accent);
        resources["BackgroundBrush"] = MakeBrush(theme.Background);
        resources["SidebarBrush"] = MakeBrush(theme.Sidebar);
        resources["PanelBrush"] = MakeBrush(theme.Panel);
        resources["PanelLightBrush"] = MakeBrush(theme.PanelLight);
        resources["CardBrush"] = MakeBrush(theme.Card);
        resources["TextBrush"] = MakeBrush(theme.Text);
        resources["MutedBrush"] = MakeBrush(theme.Muted);
        resources["BorderBrush"] = MakeBrush(theme.Border);
    }

    private static SolidColorBrush MakeBrush(string hex)
    {
        var brush = new SolidColorBrush((Color)ColorConverter.ConvertFromString(hex));
        brush.Freeze();
        return brush;
    }
    private void ProfileCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_loading || ProfileCombo.SelectedItem is not ComboBoxItem item) return;
        _settings.SelectedProfile = item.Content?.ToString() ?? "Баланс";
        ApplyProfileValues(_settings.SelectedProfile);
        DashboardProfileText.Text = _settings.SelectedProfile;
        UpdateProfileDescription();
        SaveSettings();
    }
    private void ApplyProfileValues(string profile)
    {
        switch (profile)
        {
            case "Максимум красоты":
                _settings.EffectsFpsLimit = 60; _settings.ParticleDensity = 75;
                _settings.ParticleSpeed = 55; _settings.ParticleSize = 55;
                _settings.WallpaperMotionStrength = 65; _settings.WallpaperMotionSpeed = 55;
                break;
            case "Минимум нагрузки":
                _settings.ThreeDSceneEnabled = false;
                StopDesktop3DScene();
                _settings.EffectsFpsLimit = 15; _settings.ParticleDensity = 5;
                _settings.ParticleSpeed = 20; _settings.ParticleSize = 30;
                _settings.WallpaperMotionStrength = 15; _settings.WallpaperMotionSpeed = 20;
                break;
            case "Игровой режим":
                _settings.ThreeDSceneEnabled = false;
                StopDesktop3DScene();
                _settings.EffectsFpsLimit = 30; _settings.ParticleDensity = 0;
                _settings.ParticleSpeed = 1; _settings.WallpaperMotionStrength = 0;
                break;
            default:
                _settings.EffectsFpsLimit = 30; _settings.ParticleDensity = 20;
                _settings.ParticleSpeed = 35; _settings.ParticleSize = 45;
                _settings.WallpaperMotionStrength = 35; _settings.WallpaperMotionSpeed = 50;
                break;
        }
        SetComboSelection(FpsCombo, _settings.EffectsFpsLimit.ToString());
        DensitySlider.Value = _settings.ParticleDensity;
        DensityText.Text = _settings.ParticleDensity.ToString();
        ParticleSpeedSlider.Value = _settings.ParticleSpeed;
        ParticleSizeSlider.Value = _settings.ParticleSize;
        MotionStrengthSlider.Value = _settings.WallpaperMotionStrength;
        MotionSpeedSlider.Value = _settings.WallpaperMotionSpeed;
        _desktopParticles?.UpdateSettings(_settings.ParticleDensity, _settings.EffectsFpsLimit, _settings.ParticleSpeed, _settings.ParticleSize, _settings.ParticleColor, _settings.PauseEffectsInFullscreen, _settings.LastWallpaperPath, _settings.ParticleStyle);
        _desktopWallpaper?.UpdateSettings(_settings.WallpaperMotionStrength, _settings.WallpaperMotionSpeed, _settings.PauseEffectsInFullscreen);
        if (!_settings.ThreeDSceneEnabled && _desktopWallpaper is null && _settings.WallpaperMotionEnabled
            && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath) && File.Exists(_settings.LastWallpaperPath))
            StartDesktopWallpaper(_settings.LastWallpaperPath);
    }
    private void UpdateProfileDescription()
    {
        ProfileDescription.Text = _settings.SelectedProfile switch
        {
            "Максимум красоты" => "Повышенная плотность частиц, до 60 FPS и более заметное движение обоев.",
            "Минимум нагрузки" => "Низкая плотность, 15 FPS и сдержанное движение для слабых ПК.",
            "Игровой режим" => "Отключает частицы и сводит движение обоев к минимуму. Полноэкранные приложения автоматически ставят эффекты на паузу.",
            _ => "Сбалансированные параметры для повседневной работы."
        };
    }
    private void EffectsSetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        _settings.ParticleDensity = (int)Math.Round(DensitySlider.Value);
        _settings.ParticleSpeed = (int)Math.Round(ParticleSpeedSlider.Value);
        _settings.ParticleSize = (int)Math.Round(ParticleSizeSlider.Value);
        _settings.ParticleColor = (ParticleColorCombo.SelectedItem as ComboBoxItem)?.Tag?.ToString() ?? "Auto";
        _settings.ParticleStyle = (ParticleStyleCombo.SelectedItem as ComboBoxItem)?.Tag?.ToString() ?? "Auto";
        DensityText.Text = _settings.ParticleDensity.ToString();
        if (FpsCombo.SelectedItem is ComboBoxItem selected && int.TryParse(selected.Tag?.ToString(), out int fps)) _settings.EffectsFpsLimit = fps;
        _settings.PauseEffectsInFullscreen = PauseFullscreenCheck.IsChecked == true;
        _desktopParticles?.UpdateSettings(_settings.ParticleDensity, _settings.EffectsFpsLimit, _settings.ParticleSpeed, _settings.ParticleSize, _settings.ParticleColor, _settings.PauseEffectsInFullscreen, _settings.LastWallpaperPath, _settings.ParticleStyle);
        _desktopWallpaper?.UpdateSettings(_settings.WallpaperMotionStrength, _settings.WallpaperMotionSpeed, _settings.PauseEffectsInFullscreen);
        SaveSettings();
    }

    private void DesktopParticlesSetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        _settings.DesktopParticlesEnabled = DesktopParticlesCheck.IsChecked == true;
        if (_settings.DesktopParticlesEnabled) StartDesktopParticles();
        else StopDesktopParticles();
        SaveSettings();
    }

    private void WallpaperMotionSetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        _settings.WallpaperMotionEnabled = WallpaperMotionCheck.IsChecked == true;
        if (_settings.WallpaperMotionEnabled && _settings.ThreeDSceneEnabled)
        {
            _settings.ThreeDSceneEnabled = false;
            StopDesktop3DScene();
        }
        _settings.WallpaperMotionStrength = (int)Math.Round(MotionStrengthSlider.Value);
        _settings.WallpaperMotionSpeed = (int)Math.Round(MotionSpeedSlider.Value);
        if (_settings.WallpaperMotionEnabled && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath) && File.Exists(_settings.LastWallpaperPath))
            StartDesktopWallpaper(_settings.LastWallpaperPath);
        else if (_settings.WallpaperMotionEnabled)
            SetStatus("Сначала выбери и примени обои в библиотеке.");
        else StopDesktopWallpaper();
        SaveSettings();
    }

    private void MotionSetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        _settings.WallpaperMotionStrength = (int)Math.Round(MotionStrengthSlider.Value);
        _settings.WallpaperMotionSpeed = (int)Math.Round(MotionSpeedSlider.Value);
        if (_settings.WallpaperMotionEnabled && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath) && File.Exists(_settings.LastWallpaperPath))
        {
            if (_desktopWallpaper is null) StartDesktopWallpaper(_settings.LastWallpaperPath);
            else _desktopWallpaper.UpdateSettings(_settings.WallpaperMotionStrength, _settings.WallpaperMotionSpeed, _settings.PauseEffectsInFullscreen);
        }
        SaveSettings();
    }

    private void StartDesktopParticles()
    {
        StopDesktopParticles();
        _desktopParticles = new DesktopParticlesWindow(_settings.ParticleDensity, _settings.EffectsFpsLimit, _settings.ParticleSpeed, _settings.ParticleSize, _settings.ParticleColor, _settings.PauseEffectsInFullscreen, _settings.LastWallpaperPath, _settings.ParticleStyle);
        _desktopParticles.HostingFailed += error => Dispatcher.Invoke(() =>
        {
            _desktopParticles = null;
            _settings.DesktopParticlesEnabled = false;
            _loading = true; DesktopParticlesCheck.IsChecked = false; _loading = false;
            SaveSettings(); SetStatus(error);
        });
        SetStatus("Запускаю фоновый слой частиц...");
        _desktopParticles.Show();
    }

    private void StopDesktopParticles()
    {
        if (_desktopParticles is null) return;
        var old = _desktopParticles; _desktopParticles = null; old.Close();
    }

    private void StartDesktopWallpaper(string path)
    {
        if (_settings.ThreeDSceneEnabled)
        {
            _settings.ThreeDSceneEnabled = false;
            StopDesktop3DScene();
        }
        if (_desktopWallpaper is not null)
        {
            _desktopWallpaper.UpdateSettings(_settings.WallpaperMotionStrength, _settings.WallpaperMotionSpeed, _settings.PauseEffectsInFullscreen);
            if (!string.Equals(_desktopWallpaperPath, path, StringComparison.OrdinalIgnoreCase))
            {
                _desktopWallpaper.ChangeWallpaper(path);
                _desktopWallpaperPath = path;
            }
            return;
        }

        StopDesktopWallpaper();
        _desktopWallpaperPath = path;
        _desktopWallpaper = new DesktopWallpaperWindow(path, _settings.WallpaperMotionStrength, _settings.WallpaperMotionSpeed, _settings.PauseEffectsInFullscreen);
        _desktopWallpaper.HostingFailed += error => Dispatcher.Invoke(() =>
        {
            _desktopWallpaper = null;
            _desktopWallpaperPath = null;
            SetStatus(error + " Обычные статичные обои Windows сохранены.");
        });
        SetStatus("Слой движения обоев запущен. Эффект будет заметен на рабочем столе.");
        _desktopWallpaper.Show();
    }

    private void StopDesktopWallpaper()
    {
        if (_desktopWallpaper is null) return;
        var old = _desktopWallpaper; _desktopWallpaper = null; _desktopWallpaperPath = null; old.Close();
    }

    private void Start3DScene_Click(object sender, RoutedEventArgs e)
    {
        string scene = (Scene3DCombo.SelectedItem as ComboBoxItem)?.Tag?.ToString() ?? "Forest Road";
        _settings.ThreeDSceneName = scene;
        _settings.ThreeDSceneEnabled = true;
        StartDesktop3DScene(scene);
        SaveSettings();
    }

    private void Stop3DScene_Click(object sender, RoutedEventArgs e)
    {
        _settings.ThreeDSceneEnabled = false;
        StopDesktop3DScene();
        if (_settings.WallpaperMotionEnabled && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath)
            && File.Exists(_settings.LastWallpaperPath))
            StartDesktopWallpaper(_settings.LastWallpaperPath);
        SaveSettings();
        SetStatus("3D-сцена остановлена.");
    }

    private void StartDesktop3DScene(string scene)
    {
        try
        {
            StopDesktopWallpaper();
            StopDesktop3DScene();
            _desktop3DScene = new Desktop3DSceneWindow(scene);
            _desktop3DScene.HostingFailed += error => Dispatcher.Invoke(() =>
            {
                _desktop3DScene = null;
                _settings.ThreeDSceneEnabled = false;
                SaveSettings();
                SetStatus(error);
                if (_settings.WallpaperMotionEnabled && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath)
                    && File.Exists(_settings.LastWallpaperPath))
                    StartDesktopWallpaper(_settings.LastWallpaperPath);
            });
            _desktop3DScene.Show();
            if (_desktop3DScene is not null)
                SetStatus($"Запущена настоящая 3D-сцена: {scene}.");
        }
        catch (Exception ex)
        {
            _desktop3DScene = null;
            _settings.ThreeDSceneEnabled = false;
            StartupDiagnostics.Write("3D desktop scene", ex);
            SaveSettings();
            SetStatus("Не удалось запустить 3D-сцену. Подробности записаны в startup.log.");
            if (_settings.WallpaperMotionEnabled && !string.IsNullOrWhiteSpace(_settings.LastWallpaperPath)
                && File.Exists(_settings.LastWallpaperPath))
                StartDesktopWallpaper(_settings.LastWallpaperPath);
        }
    }

    private void StopDesktop3DScene()
    {
        if (_desktop3DScene is null) return;
        var old = _desktop3DScene;
        _desktop3DScene = null;
        old.Close();
    }

    private void AdaptiveSetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        _settings.AdaptiveEnabled = AdaptiveCheck.IsChecked == true;
        LearnCheck.IsEnabled = _settings.AdaptiveEnabled;
        AutoApplyCheck.IsEnabled = _settings.AdaptiveEnabled;
        _settings.LearnFromChoices = LearnCheck.IsChecked == true;
        _settings.AutoApplySuggestions = _settings.AdaptiveEnabled && AutoApplyCheck.IsChecked == true;
        if (_settings.AutoApplySuggestions)
        {
            _settings.ParticleColor = "Auto";
            _settings.ParticleStyle = "Auto";
            SetComboSelection(ParticleColorCombo, "Auto");
            SetComboSelection(ParticleStyleCombo, "Auto");
            _desktopParticles?.UpdateSettings(_settings.ParticleDensity, _settings.EffectsFpsLimit, _settings.ParticleSpeed, _settings.ParticleSize, "Auto", _settings.PauseEffectsInFullscreen, _settings.LastWallpaperPath, "Auto");
        }
        DashboardThemeText.Text = _settings.SelectedTheme;
        SaveSettings();
    }
    private void ClearHistory_Click(object sender, RoutedEventArgs e)
    {
        _adaptive.ClearHistory(_settings); SaveSettings(); UpdateAdaptiveSummary(); SetStatus("История предпочтений очищена.");
    }
    private void RecordSample_Click(object sender, RoutedEventArgs e)
    {
        _adaptive.RecordChoice(_settings, "Тестовая тема"); SaveSettings(); UpdateAdaptiveSummary(); SetStatus("Тестовый выбор сохранён локально.");
    }
    private void UpdateAdaptiveSummary()
    {
        string? top = _adaptive.GetMostFrequentChoice(_settings);
        int total = _settings.PreferenceCounts.Values.Sum();
        TopPreferenceText.Text = top is null ? "Пока нет данных" : $"{top} · всего выборов: {total}";
    }
    private void AutoRotateSetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        _settings.AutoRotateWallpapers = AutoRotateCheck.IsChecked == true;
        _settings.RotateFavoritesOnly = RotateFavoritesCheck.IsChecked == true;
        _settings.AutoRotateIntervalMinutes = ReadRotationInterval();
        if (_settings.AutoRotateWallpapers)
        {
            _settings.LastAutoRotateUtc = DateTimeOffset.UtcNow;
            _rotationTimer.Start();
            AutoRotateStatusText.Text = $"Автосмена включена · интервал {_settings.AutoRotateIntervalMinutes} мин.";
            SetStatus("Автоматическая смена обоев включена.");
        }
        else
        {
            _rotationTimer.Stop();
            AutoRotateStatusText.Text = "Автоматизация выключена.";
            SetStatus("Автоматическая смена обоев выключена.");
        }
        SaveSettings();
    }

    private void AutoRotateInterval_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (_loading || AutoRotateIntervalCombo.SelectedItem is not ComboBoxItem) return;
        _settings.AutoRotateIntervalMinutes = ReadRotationInterval();
        if (_settings.AutoRotateWallpapers) _settings.LastAutoRotateUtc = DateTimeOffset.UtcNow;
        AutoRotateStatusText.Text = _settings.AutoRotateWallpapers
            ? $"Автосмена включена · интервал {_settings.AutoRotateIntervalMinutes} мин."
            : "Автоматизация выключена.";
        SaveSettings();
    }

    private int ReadRotationInterval()
    {
        return AutoRotateIntervalCombo.SelectedItem is ComboBoxItem item
            && int.TryParse(item.Tag?.ToString(), out int minutes)
            ? minutes : 30;
    }

    private void CheckWallpaperRotation()
    {
        if (!_settings.AutoRotateWallpapers) { _rotationTimer.Stop(); return; }
        DateTimeOffset last = _settings.LastAutoRotateUtc ?? DateTimeOffset.UtcNow;
        if (DateTimeOffset.UtcNow - last < TimeSpan.FromMinutes(_settings.AutoRotateIntervalMinutes)) return;

        try
        {
            var candidates = _library.GetAll()
                .Where(w => !_settings.RotateFavoritesOnly
                    || _settings.FavoriteWallpapers.Contains(Path.GetFullPath(w.Path), StringComparer.OrdinalIgnoreCase))
                .Where(w => !string.Equals(Path.GetFullPath(w.Path), _settings.LastWallpaperPath, StringComparison.OrdinalIgnoreCase))
                .ToList();
            if (candidates.Count == 0)
            {
                AutoRotateStatusText.Text = _settings.RotateFavoritesOnly
                    ? "Добавь хотя бы два изображения в избранное для автосмены."
                    : "В библиотеке пока нет другого изображения для смены.";
                _settings.LastAutoRotateUtc = DateTimeOffset.UtcNow;
                SaveSettings();
                return;
            }

            var next = candidates[Random.Shared.Next(candidates.Count)];
            _wallpaper.SetWallpaper(next.Path);
            _settings.LastWallpaperPath = next.Path;
            _settings.LastAutoRotateUtc = DateTimeOffset.UtcNow;
            if (_settings.WallpaperMotionEnabled) StartDesktopWallpaper(next.Path);
            _desktopParticles?.UpdateSettings(_settings.ParticleDensity, _settings.EffectsFpsLimit,
                _settings.ParticleSpeed, _settings.ParticleSize, _settings.ParticleColor,
                _settings.PauseEffectsInFullscreen, next.Path, _settings.ParticleStyle);
            WallpaperMood mood = WallpaperMoodAnalyzer.Analyze(next.Path);
            MoodRecommendationText.Text = $"{mood.MoodName} · тема: {mood.RecommendedTheme} · частицы: {mood.ParticleStyle}.";
            AutoRotateStatusText.Text = $"Последняя смена: {DateTime.Now:HH:mm} · {next.Name}";
            SaveSettings();
            SetStatus($"Автоматически применены обои: {next.Name}.");
        }
        catch (Exception ex)
        {
            StartupDiagnostics.Write("Wallpaper rotation", ex);
            AutoRotateStatusText.Text = "Не удалось сменить обои. Подробности в startup.log.";
            _settings.LastAutoRotateUtc = DateTimeOffset.UtcNow;
            SaveSettings();
        }
    }

    private void StartupSetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        try
        {
            bool enabled = StartupCheck.IsChecked == true;
            _startup.SetEnabled(enabled); _settings.StartupEnabled = enabled; SaveSettings();
            SetStatus(enabled ? "Автозапуск включён для текущего пользователя." : "Автозапуск отключён.");
        }
        catch (Exception ex)
        {
            _loading = true;
            StartupCheck.IsChecked = SafeReadStartup();
            _loading = false;
            ShowError("Не удалось изменить автозапуск", ex.Message);
        }
    }
    private void MotionPreview_Click(object sender, RoutedEventArgs e)
    {
        if (WallpaperList.SelectedItem is not WallpaperEntry item)
        {
            SetStatus("Сначала выбери обои для предпросмотра.");
            return;
        }
        if (!File.Exists(item.Path))
        {
            SetStatus("Файл обоев не найден.");
            return;
        }
        new WallpaperMotionPreviewWindow(item.Path, _settings.WallpaperMotionStrength, _settings.WallpaperMotionSpeed).Show();
    }

    private void PreviewEffects_Click(object sender, RoutedEventArgs e)
    {
        if (_particlePreview is { IsVisible: true }) { _particlePreview.Activate(); return; }
        _particlePreview = new ParticlePreviewWindow(_settings.ParticleDensity, _settings.EffectsFpsLimit);
        _particlePreview.Closed += (_, _) => _particlePreview = null;
        _particlePreview.Show();
    }
    private void OpenSettingsFolder_Click(object sender, RoutedEventArgs e)
    {
        try { Directory.CreateDirectory(_store.SettingsDirectory); Process.Start(new ProcessStartInfo { FileName = _store.SettingsDirectory, UseShellExecute = true }); }
        catch (Exception ex) { ShowError("Не удалось открыть папку", ex.Message); }
    }
    private void SaveSettings()
    {
        _saveTimer.Stop();
        _saveTimer.Start();
    }

    private void SaveSettingsNow()
    {
        _saveTimer.Stop();
        try { _store.Save(_settings); }
        catch (Exception ex) { ShowError("Не удалось сохранить настройки", ex.Message); }
    }

    private void SetStatus(string message) => StatusText.Text = message;

    protected override void OnClosed(EventArgs e)
    {
        _rotationTimer.Stop();
        _desktopRecoveryTimer.Stop();
        SystemEvents.DisplaySettingsChanged -= SystemEvents_DisplaySettingsChanged;
        SystemEvents.PowerModeChanged -= SystemEvents_PowerModeChanged;
        SystemEvents.SessionSwitch -= SystemEvents_SessionSwitch;
        SaveSettingsNow();
        _particlePreview?.Close();
        StopDesktopParticles();
        StopDesktopWallpaper();
        StopDesktop3DScene();
        base.OnClosed(e);
    }
    private void ShowError(string title, string message) { MessageBox.Show(this, message, title, MessageBoxButton.OK, MessageBoxImage.Warning); SetStatus(title + ": " + message); }
}
