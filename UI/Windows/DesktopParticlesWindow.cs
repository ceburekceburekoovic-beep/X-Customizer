using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;
using System.Windows.Threading;
using XCustomizer.Services;

namespace XCustomizer;

/// <summary>Lightweight passive particle layer hosted behind desktop icons.</summary>
public sealed class DesktopParticlesWindow : Window
{
    private readonly Canvas _canvas = new();
    private readonly List<Particle> _particles = new();
    private readonly Random _random = new();
    private readonly DispatcherTimer _timer;
    private int _density;
    private int _speed;
    private int _size;
    private string _color;
    private bool _pauseInFullscreen;

    private sealed class Particle(Shape shape, double x, double y, double vx, double vy)
    {
        public Shape Shape { get; } = shape;
        public double X = x, Y = y, Vx = vx, Vy = vy;
    }

    public event Action<string>? HostingFailed;

    public DesktopParticlesWindow(int density, int fps, int speed, int size, string color, bool pauseInFullscreen)
    {
        _density = Math.Clamp(density, 0, 100);
        _speed = Math.Clamp(speed, 1, 100);
        _size = Math.Clamp(size, 10, 100);
        _color = color;
        _pauseInFullscreen = pauseInFullscreen;
        Title = "X-Customizer Desktop Particles";
        WindowStyle = WindowStyle.None;
        ResizeMode = ResizeMode.NoResize;
        ShowInTaskbar = false;
        ShowActivated = false;
        Topmost = false;
        Width = SystemParameters.PrimaryScreenWidth;
        Height = SystemParameters.PrimaryScreenHeight;
        Background = Brushes.Transparent;
        AllowsTransparency = true;
        Content = _canvas;

        _timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(1000d / Math.Clamp(fps, 10, 60)) };
        _timer.Tick += (_, _) => Animate();
        Loaded += (_, _) => Rebuild();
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

    public void UpdateSettings(int density, int fps, int speed, int size, string color, bool pauseInFullscreen)
    {
        int nextDensity = Math.Clamp(density, 0, 100);
        int nextSpeed = Math.Clamp(speed, 1, 100);
        int nextSize = Math.Clamp(size, 10, 100);
        string nextColor = color is "Ice" or "White" or "Gold" ? color : "Crimson";
        bool visualChange = nextDensity != _density || nextSize != _size || nextColor != _color;

        _density = nextDensity;
        _speed = nextSpeed;
        _size = nextSize;
        _color = nextColor;
        _pauseInFullscreen = pauseInFullscreen;
        _timer.Interval = TimeSpan.FromMilliseconds(1000d / Math.Clamp(fps, 10, 60));
        if (visualChange) Rebuild();
    }

    private void Rebuild()
    {
        if (!IsLoaded) return;
        _timer.Stop();
        _canvas.Children.Clear();
        _particles.Clear();
        int count = (int)Math.Round(_density * 0.7);
        double width = Math.Max(1, ActualWidth);
        double height = Math.Max(1, ActualHeight);
        Color baseColor = _color switch
        {
            "Ice" => Color.FromRgb(115, 205, 255),
            "White" => Color.FromRgb(235, 240, 248),
            "Gold" => Color.FromRgb(255, 190, 100),
            _ => Color.FromRgb(235, 82, 105)
        };

        for (int i = 0; i < count; i++)
        {
            double radius = (1.0 + _random.NextDouble() * 2.8) * (_size / 45.0);
            var shape = new Ellipse
            {
                Width = radius * 2,
                Height = radius * 2,
                Fill = new SolidColorBrush(Color.FromArgb((byte)_random.Next(65, 155), baseColor.R, baseColor.G, baseColor.B))
            };
            double x = _random.NextDouble() * width;
            double y = _random.NextDouble() * height;
            _canvas.Children.Add(shape);
            Canvas.SetLeft(shape, x);
            Canvas.SetTop(shape, y);
            double velocity = 0.15 + _random.NextDouble() * 0.45;
            _particles.Add(new Particle(shape, x, y,
                (_random.NextDouble() - 0.5) * velocity,
                velocity * (0.35 + _random.NextDouble())));
        }
        _timer.Start();
    }

    private void Animate()
    {
        if (_pauseInFullscreen && DesktopLayerHost.IsFullscreenForeground()) return;
        double width = Math.Max(1, _canvas.ActualWidth);
        double height = Math.Max(1, _canvas.ActualHeight);
        double multiplier = _speed / 35.0;
        foreach (var p in _particles)
        {
            p.X += p.Vx * multiplier;
            p.Y += p.Vy * multiplier;
            if (p.Y > height + 12) { p.Y = -12; p.X = _random.NextDouble() * width; }
            if (p.X < -12) p.X = width + 12;
            else if (p.X > width + 12) p.X = -12;
            Canvas.SetLeft(p.Shape, p.X);
            Canvas.SetTop(p.Shape, p.Y);
        }
    }
}
