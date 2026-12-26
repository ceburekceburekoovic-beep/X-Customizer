using System;
using System.Collections.Generic;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Effects;
using System.Windows.Shapes;
using System.Windows.Threading;
using XCustomizer.Services;

namespace XCustomizer;

public sealed class DesktopParticlesWindow : Window
{
    private readonly Canvas _canvas = new();
    private readonly List<Particle> _particles = new();
    private readonly Random _random = new();
    private readonly DispatcherTimer _timer;
    private int _density, _speed, _size;
    private string _color, _style, _wallpaperPath;
    private bool _pauseInFullscreen;
    private string _activeStyle = "Dust";
    private double _time;

    private sealed class Particle(Shape shape, double x, double y, double vx, double vy, double phase)
    {
        public Shape Shape { get; } = shape;
        public double X = x, Y = y, Vx = vx, Vy = vy, Phase = phase;
    }

    public event Action<string>? HostingFailed;

    public DesktopParticlesWindow(int density, int fps, int speed, int size, string color,
        bool pauseInFullscreen, string? wallpaperPath, string style)
    {
        _density = Math.Clamp(density, 0, 100);
        _speed = Math.Clamp(speed, 1, 100);
        _size = Math.Clamp(size, 10, 100);
        _color = color;
        _style = style;
        _wallpaperPath = wallpaperPath ?? string.Empty;
        _pauseInFullscreen = pauseInFullscreen;

        Title = "X-Customizer Desktop Particles";
        WindowStyle = WindowStyle.None;
        ResizeMode = ResizeMode.NoResize;
        ShowInTaskbar = false;
        ShowActivated = false;
        Topmost = false;
        WindowStartupLocation = WindowStartupLocation.Manual;
        Left = SystemParameters.VirtualScreenLeft;
        Top = SystemParameters.VirtualScreenTop;
        Width = SystemParameters.VirtualScreenWidth;
        Height = SystemParameters.VirtualScreenHeight;
        Background = Brushes.Transparent;
        AllowsTransparency = true;
        Content = _canvas;

        _timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(1000d / Math.Clamp(fps, 15, 60)) };
        _timer.Tick += (_, _) => Animate();
        Loaded += (_, _) => { Rebuild(); _timer.Start(); };
        Closed += (_, _) => _timer.Stop();
        SourceInitialized += (_, _) =>
        {
            if (!DesktopLayerHost.Attach(this, aboveOtherLayers: true, out string error))
            {
                HostingFailed?.Invoke(error);
                Close();
            }
        };
        SizeChanged += (_, _) => Rebuild();
    }

    public void UpdateSettings(int density, int fps, int speed, int size, string color,
        bool pauseInFullscreen, string? wallpaperPath, string style)
    {
        int nextDensity = Math.Clamp(density, 0, 100);
        int nextSpeed = Math.Clamp(speed, 1, 100);
        int nextSize = Math.Clamp(size, 10, 100);
        string nextColor = color is "Crimson" or "Ice" or "White" or "Gold" ? color : "Auto";
        string nextStyle = style is "Dust" or "Snow" or "Embers" or "Fireflies" or "Aurora" ? style : "Auto";
        string nextPath = wallpaperPath ?? string.Empty;
        bool visualChange = nextDensity != _density || nextSize != _size || nextColor != _color
            || nextStyle != _style || !string.Equals(nextPath, _wallpaperPath, StringComparison.OrdinalIgnoreCase);

        _density = nextDensity; _speed = nextSpeed; _size = nextSize;
        _color = nextColor; _style = nextStyle; _wallpaperPath = nextPath;
        _pauseInFullscreen = pauseInFullscreen;
        _timer.Interval = TimeSpan.FromMilliseconds(1000d / Math.Clamp(fps, 15, 60));
        if (visualChange) Rebuild();
    }

    private (Color color, string style) ResolveMood()
    {
        WallpaperMood mood = WallpaperMoodAnalyzer.Analyze(_wallpaperPath);
        Color color = _color switch
        {
            "Crimson" => Color.FromRgb(238, 92, 112),
            "Ice" => Color.FromRgb(125, 210, 255),
            "White" => Color.FromRgb(235, 242, 255),
            "Gold" => Color.FromRgb(255, 195, 115),
            _ => mood.Accent
        };
        string style = _style == "Auto" ? mood.ParticleStyle : _style;
        return (color, style);
    }

    private void Rebuild()
    {
        if (!IsLoaded) return;
        _canvas.Children.Clear();
        _particles.Clear();
        int count = (int)Math.Round(_density * 1.15);
        if (count == 0) return;

        double width = Math.Max(1, ActualWidth), height = Math.Max(1, ActualHeight);
        var (accent, style) = ResolveMood();
        _activeStyle = style;
        for (int i = 0; i < count; i++)
        {
            double scale = _size / 50.0;
            double radius = (style == "Snow" ? 1.8 : 1.1) + _random.NextDouble() * (style == "Fireflies" ? 3.2 : 2.4);
            radius *= scale;
            Color particleColor = style switch
            {
                "Snow" => Color.FromRgb(220, 239, 255),
                "Embers" => Color.FromRgb(255, (byte)_random.Next(105, 190), 72),
                "Fireflies" => Color.FromRgb(220, 255, 150),
                "Aurora" => accent,
                _ => accent
            };
            byte alpha = (byte)(style == "Dust" ? _random.Next(35, 95) : _random.Next(80, 175));
            var center = new SolidColorBrush(Color.FromArgb(alpha, particleColor.R, particleColor.G, particleColor.B));
            var edge = new SolidColorBrush(Color.FromArgb(0, particleColor.R, particleColor.G, particleColor.B));
            var shape = new Ellipse
            {
                Width = radius * 2,
                Height = radius * 2,
                Fill = new RadialGradientBrush(new GradientStopCollection
                {
                    new GradientStop(center.Color, 0),
                    new GradientStop(Color.FromArgb((byte)(alpha / 2), particleColor.R, particleColor.G, particleColor.B), .35),
                    new GradientStop(edge.Color, 1)
                })
            };
            if (style == "Fireflies") shape.Effect = new BlurEffect { Radius = 2.5, KernelType = KernelType.Gaussian };
            double x = _random.NextDouble() * width, y = _random.NextDouble() * height;
            _canvas.Children.Add(shape);
            Canvas.SetLeft(shape, x); Canvas.SetTop(shape, y);

            double velocity = 0.12 + _random.NextDouble() * 0.38;
            double vx = (_random.NextDouble() - .5) * velocity;
            double vy = style switch
            {
                "Snow" => velocity * (.2 + _random.NextDouble() * .5),
                "Embers" => -velocity * (.35 + _random.NextDouble()),
                "Fireflies" => (_random.NextDouble() - .5) * velocity * .55,
                "Aurora" => (_random.NextDouble() - .5) * velocity * .2,
                _ => velocity * (.15 + _random.NextDouble() * .4)
            };
            _particles.Add(new Particle(shape, x, y, vx, vy, _random.NextDouble() * Math.PI * 2));
        }
    }

    private void Animate()
    {
        // Desktop shell windows cover the screen too; they must never trigger fullscreen pause.
        if (_pauseInFullscreen && DesktopLayerHost.IsFullscreenForeground()) return;
        double width = Math.Max(1, _canvas.ActualWidth), height = Math.Max(1, _canvas.ActualHeight);
        double multiplier = _speed / 35.0;
        _time += .045 * multiplier;

        foreach (var p in _particles)
        {
            p.X += p.Vx * multiplier;
            p.Y += p.Vy * multiplier;
            if (p.Y > height + 18) { p.Y = -18; p.X = _random.NextDouble() * width; }
            else if (p.Y < -18) { p.Y = height + 18; p.X = _random.NextDouble() * width; }
            if (p.X < -18) p.X = width + 18;
            else if (p.X > width + 18) p.X = -18;

            if (_activeStyle == "Fireflies")
                p.Shape.Opacity = .55 + .4 * (0.5 + .5 * Math.Sin(_time + p.Phase));
            Canvas.SetLeft(p.Shape, p.X);
            Canvas.SetTop(p.Shape, p.Y);
        }
    }
}
