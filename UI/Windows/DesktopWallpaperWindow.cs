using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Media.Animation;
using System.Windows.Controls;
using System.Windows.Threading;
using XCustomizer.Services;

namespace XCustomizer;

/// <summary>Subtle animated 2D camera motion hosted behind desktop icons.</summary>
public sealed class DesktopWallpaperWindow : Window
{
    private readonly Image _image = new();
    private readonly Image _transitionImage = new();
    private readonly Grid _root = new();
    private readonly ScaleTransform _scale = new(1.08, 1.08);
    private readonly TranslateTransform _translate = new();
    private readonly DispatcherTimer _timer;
    private int _strength;
    private int _speed;
    private bool _pauseInFullscreen;
    private double _time;
    private int _transitionGeneration;

    public event Action<string>? HostingFailed;

    public DesktopWallpaperWindow(string imagePath, int strength, int speed, bool pauseInFullscreen)
    {
        _strength = Math.Clamp(strength, 0, 100);
        _speed = Math.Clamp(speed, 1, 100);
        _pauseInFullscreen = pauseInFullscreen;
        Title = "X-Customizer Desktop Wallpaper";
        WindowStyle = WindowStyle.None;
        ResizeMode = ResizeMode.NoResize;
        ShowInTaskbar = false;
        ShowActivated = false;
        Topmost = false;
        Width = SystemParameters.PrimaryScreenWidth;
        Height = SystemParameters.PrimaryScreenHeight;
        Left = 0;
        Top = 0;
        Background = Brushes.Black;
        Content = _root;

        var transforms = new TransformGroup();
        transforms.Children.Add(_scale);
        transforms.Children.Add(_translate);
        _image.RenderTransform = transforms;
        _transitionImage.RenderTransform = transforms;
        _image.RenderTransformOrigin = new Point(0.5, 0.5);
        _transitionImage.RenderTransformOrigin = new Point(0.5, 0.5);
        _image.Stretch = Stretch.UniformToFill;
        _transitionImage.Stretch = Stretch.UniformToFill;
        _image.Source = LoadBitmap(imagePath);
        _transitionImage.Opacity = 0;
        _root.Children.Add(_image);
        _root.Children.Add(_transitionImage);

        _timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(33) };
        _timer.Tick += (_, _) => Animate();
        Loaded += (_, _) => _timer.Start();
        Closed += (_, _) => _timer.Stop();
        SourceInitialized += (_, _) =>
        {
            if (!DesktopLayerHost.Attach(this, aboveOtherLayers: false, out string error))
            {
                HostingFailed?.Invoke(error);
                Close();
            }
        };
        SizeChanged += (_, _) => UpdateImageSize();
    }

    public void ChangeWallpaper(string imagePath)
    {
        if (string.IsNullOrWhiteSpace(imagePath) || !System.IO.File.Exists(imagePath))
            throw new FileNotFoundException("Файл новых обоев не найден.", imagePath);

        BitmapImage next = LoadBitmap(imagePath);
        int generation = ++_transitionGeneration;
        _transitionImage.BeginAnimation(OpacityProperty, null);
        _transitionImage.Source = next;
        _transitionImage.Opacity = 0;
        var fade = new DoubleAnimation(0, 1, TimeSpan.FromMilliseconds(900))
        {
            EasingFunction = new CubicEase { EasingMode = EasingMode.EaseInOut },
            FillBehavior = FillBehavior.HoldEnd
        };
        fade.Completed += (_, _) =>
        {
            if (generation != _transitionGeneration) return;
            _image.Source = next;
            _transitionImage.Source = null;
            _transitionImage.BeginAnimation(OpacityProperty, null);
            _transitionImage.Opacity = 0;
        };
        _transitionImage.BeginAnimation(OpacityProperty, fade);
    }

    public void UpdateSettings(int strength, int speed, bool pauseInFullscreen)
    {
        _strength = Math.Clamp(strength, 0, 100);
        _speed = Math.Clamp(speed, 1, 100);
        _pauseInFullscreen = pauseInFullscreen;
    }

    private static BitmapImage LoadBitmap(string path)
    {
        var bitmap = new BitmapImage();
        bitmap.BeginInit();
        bitmap.UriSource = new Uri(path, UriKind.Absolute);
        bitmap.CacheOption = BitmapCacheOption.OnLoad;
        bitmap.CreateOptions = BitmapCreateOptions.IgnoreImageCache;
        bitmap.EndInit();
        bitmap.Freeze();
        return bitmap;
    }

    private void UpdateImageSize()
    {
        _image.Width = Math.Max(1, ActualWidth);
        _image.Height = Math.Max(1, ActualHeight);
        _transitionImage.Width = _image.Width;
        _transitionImage.Height = _image.Height;
    }

    private void Animate()
    {
        if (_pauseInFullscreen && DesktopLayerHost.IsFullscreenForeground()) return;
        _time += 0.0010 * _speed;
        double amount = _strength / 100.0;
        _translate.X = Math.Sin(_time) * 58.0 * amount;
        _translate.Y = Math.Cos(_time * 0.72) * 34.0 * amount;
        _scale.ScaleX = 1.12 + Math.Sin(_time * 0.38) * 0.035 * amount;
        _scale.ScaleY = 1.12 + Math.Cos(_time * 0.31) * 0.035 * amount;
    }
}
