using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;
using System.Windows.Threading;

namespace XCustomizer;

/// <summary>Lightweight, user-invoked particle preview. It is not injected into the Windows shell.</summary>
public sealed class ParticlePreviewWindow : Window
{
    private readonly Canvas _canvas = new();
    private readonly List<Particle> _particles = new();
    private readonly DispatcherTimer _timer;
    private readonly Random _random = new();
    private readonly int _density;
    private readonly int _fps;

    private sealed class Particle(Shape shape, double x, double y, double vx, double vy)
    {
        public Shape Shape { get; } = shape;
        public double X = x, Y = y, Vx = vx, Vy = vy;
    }

    public ParticlePreviewWindow(int density, int fps)
    {
        _density = Math.Clamp(density, 0, 100);
        _fps = Math.Clamp(fps, 10, 60);
        Title = "X-Customizer — предпросмотр частиц";
        Width = 900; Height = 560; MinWidth = 500; MinHeight = 350;
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        Background = new SolidColorBrush(Color.FromRgb(11, 16, 25));
        Content = _canvas;
        Loaded += (_, _) => CreateParticles();
        SizeChanged += (_, _) => ClampParticles();
        _timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(1000d / _fps) };
        _timer.Tick += (_, _) => Animate();
        Closed += (_, _) => _timer.Stop();
    }

    private void CreateParticles()
    {
        _canvas.Children.Clear(); _particles.Clear();
        int count = (int)Math.Round(_density * 1.4);
        double w = Math.Max(1, ActualWidth), h = Math.Max(1, ActualHeight);
        for (int i = 0; i < count; i++)
        {
            double size = 1.5 + _random.NextDouble() * 4;
            var dot = new Ellipse
            {
                Width = size, Height = size,
                Fill = new SolidColorBrush(Color.FromArgb((byte)(70 + _random.Next(150)), 220, 75, 95)),
                Effect = null
            };
            double x = _random.NextDouble() * w, y = _random.NextDouble() * h;
            _canvas.Children.Add(dot); Canvas.SetLeft(dot, x); Canvas.SetTop(dot, y);
            _particles.Add(new Particle(dot, x, y, (_random.NextDouble() - .5) * 1.1, .25 + _random.NextDouble() * .8));
        }
        _timer.Start();
    }

    private void Animate()
    {
        double w = Math.Max(1, _canvas.ActualWidth), h = Math.Max(1, _canvas.ActualHeight);
        foreach (var p in _particles)
        {
            p.X += p.Vx; p.Y += p.Vy;
            if (p.Y > h + 8) { p.Y = -8; p.X = _random.NextDouble() * w; }
            if (p.X < -8) p.X = w + 8; else if (p.X > w + 8) p.X = -8;
            Canvas.SetLeft(p.Shape, p.X); Canvas.SetTop(p.Shape, p.Y);
        }
    }

    private void ClampParticles() { if (_particles.Count == 0 && IsLoaded) CreateParticles(); }
}
