using System.IO;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace XCustomizer.Services;

/// <summary>Creates a curated set of high-resolution original wallpapers on first launch.</summary>
internal static class BuiltInWallpaperGenerator
{
    private const int Width = 2560;
    private const int Height = 1440;

    public static void EnsureGenerated(string folder)
    {
        Directory.CreateDirectory(folder);
        var scenes = new (string Name, Action<DrawingContext, Random> Draw)[]
        {
            ("01_Mountain_Dusk.png", DrawMountainDusk),
            ("02_Aurora_Pines.png", DrawAuroraPines),
            ("03_Sakura_Night.png", DrawSakuraNight),
            ("04_Ocean_Horizon.png", DrawOcean),
            ("05_Neon_Rain.png", DrawNeonCity),
            ("06_Amber_Valley.png", DrawAmberValley),
            ("07_Moonlit_Ridge.png", DrawMoonlitRidge),
            ("08_Cosmic_Bloom.png", DrawCosmicBloom)
        };

        foreach (var scene in scenes)
        {
            string path = Path.Combine(folder, scene.Name);
            if (File.Exists(path)) continue;
            try { Render(path, scene.Draw, StableSeed(scene.Name)); }
            catch { /* A failed optional wallpaper must never prevent startup. */ }
        }
    }

    private static void Render(string path, Action<DrawingContext, Random> draw, int seed)
    {
        var visual = new DrawingVisual();
        using (DrawingContext context = visual.RenderOpen())
            draw(context, new Random(seed));

        var bitmap = new RenderTargetBitmap(Width, Height, 96, 96, PixelFormats.Pbgra32);
        bitmap.Render(visual);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(bitmap));
        using var stream = File.Create(path);
        encoder.Save(stream);
    }

    private static int StableSeed(string value)
    {
        unchecked { int h = 17; foreach (char c in value) h = h * 31 + c; return h; }
    }

    private static LinearGradientBrush Gradient(Color a, Color b, Color c)
    {
        var brush = new LinearGradientBrush();
        brush.StartPoint = new Point(0.5, 0);
        brush.EndPoint = new Point(0.5, 1);
        brush.GradientStops.Add(new GradientStop(a, 0));
        brush.GradientStops.Add(new GradientStop(b, 0.55));
        brush.GradientStops.Add(new GradientStop(c, 1));
        return brush;
    }

    private static void Polygon(DrawingContext dc, Brush brush, params Point[] points)
    {
        var geometry = new StreamGeometry();
        using (var ctx = geometry.Open())
        {
            ctx.BeginFigure(points[0], true, true);
            ctx.PolyLineTo(points.Skip(1).ToArray(), true, true);
        }
        geometry.Freeze();
        dc.DrawGeometry(brush, null, geometry);
    }

    private static void Stars(DrawingContext dc, Random r, int count, double maxY = 900)
    {
        for (int i = 0; i < count; i++)
        {
            double x = r.NextDouble() * Width, y = r.NextDouble() * maxY;
            double radius = 0.7 + r.NextDouble() * 2.4;
            byte alpha = (byte)(90 + r.Next(150));
            dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(alpha, 230, 238, 255)), null, new Point(x, y), radius, radius);
        }
    }

    private static void Noise(DrawingContext dc, Random r, int count, Color tint)
    {
        for (int i = 0; i < count; i++)
        {
            double x = r.NextDouble() * Width, y = r.NextDouble() * Height;
            byte a = (byte)r.Next(5, 22);
            dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(a, tint.R, tint.G, tint.B)), null, new Point(x, y), 0.6 + r.NextDouble() * 1.1, 0.6 + r.NextDouble() * 1.1);
        }
    }

    private static void DrawPines(DrawingContext dc, Random r, int count, double baseY, double minScale, double maxScale, Color color)
    {
        var trunk = new SolidColorBrush(Color.FromRgb(28, 27, 35));
        var leaves = new SolidColorBrush(color);
        for (int i = 0; i < count; i++)
        {
            double x = r.NextDouble() * Width;
            double scale = minScale + r.NextDouble() * (maxScale - minScale);
            double h = 110 * scale, w = 48 * scale;
            dc.DrawRectangle(trunk, null, new Rect(x - 2 * scale, baseY - h * 0.2, 4 * scale, h * 0.2));
            Polygon(dc, leaves, new Point(x, baseY - h), new Point(x - w, baseY - h * 0.35), new Point(x - w * 0.48, baseY - h * 0.38), new Point(x - w * 0.82, baseY - h * 0.08), new Point(x + w * 0.82, baseY - h * 0.08), new Point(x + w * 0.48, baseY - h * 0.38), new Point(x + w, baseY - h * 0.35));
        }
    }

    private static void DrawMountainDusk(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(18, 27, 55), Color.FromRgb(90, 63, 102), Color.FromRgb(244, 139, 105)), null, new Rect(0, 0, Width, Height));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(190, 255, 197, 151)), null, new Point(1900, 500), 145, 145);
        Polygon(dc, new SolidColorBrush(Color.FromRgb(42, 48, 77)), new Point(0, 1040), new Point(500, 450), new Point(830, 820), new Point(1300, 350), new Point(1810, 900), new Point(2200, 520), new Point(Width, 1000), new Point(Width, Height), new Point(0, Height));
        Polygon(dc, new SolidColorBrush(Color.FromRgb(23, 35, 54)), new Point(0, 1190), new Point(460, 760), new Point(850, 1120), new Point(1390, 690), new Point(1900, 1150), new Point(2320, 790), new Point(Width, 1100), new Point(Width, Height), new Point(0, Height));
        Polygon(dc, new SolidColorBrush(Color.FromRgb(12, 27, 39)), new Point(0, 1260), new Point(520, 1040), new Point(920, 1280), new Point(1460, 1000), new Point(2010, 1290), new Point(Width, 1110), new Point(Width, Height), new Point(0, Height));
        DrawPines(dc, r, 80, 1440, 0.6, 1.45, Color.FromRgb(8, 24, 31));
        Noise(dc, r, 26000, Color.FromRgb(255, 218, 196));
    }

    private static void DrawAuroraPines(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(5, 14, 31), Color.FromRgb(8, 42, 57), Color.FromRgb(12, 20, 38)), null, new Rect(0, 0, Width, Height));
        Stars(dc, r, 520, 1050);
        for (int i = 0; i < 7; i++)
        {
            var geo = new StreamGeometry();
            using (var c = geo.Open())
            {
                c.BeginFigure(new Point(-100, 520 + i * 18), false, false);
                c.BezierTo(new Point(700, 140 + i * 24), new Point(1400, 730 - i * 16), new Point(2660, 270 + i * 20), true, false);
            }
            var pen = new Pen(new SolidColorBrush(Color.FromArgb((byte)(34 + i * 5), 65, 244, 193)), 65 - i * 5);
            dc.DrawGeometry(null, pen, geo);
        }
        Polygon(dc, new SolidColorBrush(Color.FromRgb(8, 28, 37)), new Point(0, 1120), new Point(500, 780), new Point(930, 1100), new Point(1400, 720), new Point(1900, 1090), new Point(Width, 780), new Point(Width, Height), new Point(0, Height));
        DrawPines(dc, r, 110, 1440, 0.55, 1.55, Color.FromRgb(4, 20, 28));
        Noise(dc, r, 30000, Color.FromRgb(100, 240, 208));
    }

    private static void DrawSakuraNight(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(20, 20, 49), Color.FromRgb(87, 48, 88), Color.FromRgb(224, 120, 132)), null, new Rect(0, 0, Width, Height));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(220, 255, 218, 207)), null, new Point(1850, 420), 130, 130);
        Stars(dc, r, 260, 850);
        var branchPen = new Pen(new SolidColorBrush(Color.FromRgb(35, 25, 42)), 28);
        dc.DrawLine(branchPen, new Point(-60, 1200), new Point(780, 400));
        dc.DrawLine(new Pen(branchPen.Brush, 17), new Point(330, 820), new Point(50, 500));
        dc.DrawLine(new Pen(branchPen.Brush, 15), new Point(520, 650), new Point(840, 280));
        for (int i = 0; i < 1800; i++)
        {
            double x = r.NextDouble() * Width, y = r.NextDouble() * 1000;
            double size = 2 + r.NextDouble() * 9;
            byte alpha = (byte)r.Next(55, 190);
            dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(alpha, (byte)r.Next(220, 256), (byte)r.Next(130, 195), (byte)r.Next(165, 225))), null, new Point(x, y), size, size * 0.62);
        }
        Polygon(dc, new SolidColorBrush(Color.FromRgb(28, 22, 42)), new Point(0, 1280), new Point(Width, 1180), new Point(Width, Height), new Point(0, Height));
        Noise(dc, r, 25000, Color.FromRgb(255, 177, 205));
    }

    private static void DrawOcean(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(17, 47, 76), Color.FromRgb(46, 111, 139), Color.FromRgb(13, 35, 59)), null, new Rect(0, 0, Width, Height));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(220, 255, 220, 171)), null, new Point(1770, 490), 115, 115);
        dc.DrawRectangle(new LinearGradientBrush(Color.FromArgb(170, 241, 161, 130), Color.FromArgb(0, 241, 161, 130), 90), null, new Rect(0, 700, Width, 180));
        dc.DrawRectangle(Gradient(Color.FromRgb(20, 75, 100), Color.FromRgb(8, 40, 67), Color.FromRgb(4, 20, 40)), null, new Rect(0, 740, Width, 700));
        for (int i = 0; i < 500; i++)
        {
            double y = 770 + r.NextDouble() * 620;
            double x = r.NextDouble() * Width;
            double length = 20 + r.NextDouble() * 180;
            dc.DrawLine(new Pen(new SolidColorBrush(Color.FromArgb((byte)r.Next(12, 65), 150, 207, 220)), 1 + r.NextDouble() * 2), new Point(x, y), new Point(x + length, y + r.NextDouble() * 3));
        }
        Noise(dc, r, 35000, Color.FromRgb(115, 191, 220));
    }

    private static void DrawNeonCity(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(8, 11, 28), Color.FromRgb(34, 20, 54), Color.FromRgb(9, 17, 31)), null, new Rect(0, 0, Width, Height));
        for (int i = 0; i < 42; i++)
        {
            double w = 35 + r.NextDouble() * 100, h = 180 + r.NextDouble() * 650;
            double x = i * 66 - 30;
            dc.DrawRectangle(new SolidColorBrush(Color.FromRgb(13, 19, 38)), null, new Rect(x, 1150 - h, w, h + 290));
            for (double wy = 1170 - h; wy < 1130; wy += 38)
                for (double wx = x + 10; wx < x + w - 5; wx += 25)
                    if (r.NextDouble() > 0.38)
                        dc.DrawRectangle(new SolidColorBrush(Color.FromArgb((byte)r.Next(55, 180), (byte)(r.Next(2) == 0 ? 80 : 30), (byte)(r.Next(2) == 0 ? 215 : 160), 255)), null, new Rect(wx, wy, 7, 13));
        }
        var road = new LinearGradientBrush(Color.FromRgb(9, 14, 28), Color.FromRgb(35, 18, 48), 90);
        dc.DrawRectangle(road, null, new Rect(0, 1120, Width, 320));
        for (int i = 0; i < 24; i++)
        {
            double x = r.NextDouble() * Width;
            dc.DrawLine(new Pen(new SolidColorBrush(Color.FromArgb(90, 235, 47, 130)), 2), new Point(x, 1120), new Point(x + r.Next(-100, 100), 1440));
        }
        Noise(dc, r, 32000, Color.FromRgb(190, 90, 210));
    }

    private static void DrawAmberValley(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(40, 29, 48), Color.FromRgb(169, 93, 66), Color.FromRgb(238, 177, 105)), null, new Rect(0, 0, Width, Height));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(210, 255, 212, 151)), null, new Point(610, 520), 125, 125);
        Polygon(dc, new SolidColorBrush(Color.FromRgb(104, 64, 59)), new Point(0, 980), new Point(390, 600), new Point(770, 930), new Point(1200, 510), new Point(1710, 950), new Point(2130, 570), new Point(Width, 950), new Point(Width, Height), new Point(0, Height));
        Polygon(dc, new SolidColorBrush(Color.FromRgb(54, 43, 48)), new Point(0, 1150), new Point(480, 900), new Point(940, 1170), new Point(1400, 820), new Point(1900, 1200), new Point(Width, 920), new Point(Width, Height), new Point(0, Height));
        DrawPines(dc, r, 72, 1440, 0.55, 1.5, Color.FromRgb(31, 33, 39));
        Noise(dc, r, 27000, Color.FromRgb(255, 192, 128));
    }

    private static void DrawMoonlitRidge(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(4, 12, 29), Color.FromRgb(21, 39, 68), Color.FromRgb(30, 48, 65)), null, new Rect(0, 0, Width, Height));
        Stars(dc, r, 700, 950);
        dc.DrawEllipse(new SolidColorBrush(Color.FromRgb(205, 220, 231)), null, new Point(1960, 340), 100, 100);
        Polygon(dc, new SolidColorBrush(Color.FromRgb(46, 63, 82)), new Point(0, 1070), new Point(550, 420), new Point(930, 850), new Point(1410, 300), new Point(1840, 830), new Point(2250, 430), new Point(Width, 920), new Point(Width, Height), new Point(0, Height));
        Polygon(dc, new SolidColorBrush(Color.FromRgb(14, 30, 45)), new Point(0, 1210), new Point(450, 870), new Point(920, 1200), new Point(1370, 760), new Point(1900, 1190), new Point(Width, 850), new Point(Width, Height), new Point(0, Height));
        DrawPines(dc, r, 130, 1440, 0.45, 1.6, Color.FromRgb(5, 18, 31));
        Noise(dc, r, 30000, Color.FromRgb(160, 194, 225));
    }

    private static void DrawCosmicBloom(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Gradient(Color.FromRgb(9, 8, 33), Color.FromRgb(45, 18, 76), Color.FromRgb(12, 20, 49)), null, new Rect(0, 0, Width, Height));
        Stars(dc, r, 1100);
        for (int i = 0; i < 15; i++)
        {
            double radius = 90 + i * 33;
            var brush = new SolidColorBrush(Color.FromArgb((byte)(12 + i), (byte)(110 + i * 4), (byte)(65 + i * 3), 235));
            dc.DrawEllipse(null, new Pen(brush, 20), new Point(1280, 700), radius, radius * 0.72);
        }
        for (int i = 0; i < 900; i++)
        {
            double angle = r.NextDouble() * Math.PI * 2;
            double radius = 80 + r.NextDouble() * 850;
            double x = 1280 + Math.Cos(angle) * radius;
            double y = 700 + Math.Sin(angle) * radius * 0.68;
            double s = 1 + r.NextDouble() * 4;
            dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)r.Next(50, 180), (byte)r.Next(90, 220), (byte)r.Next(80, 200), 255)), null, new Point(x, y), s, s);
        }
        Noise(dc, r, 36000, Color.FromRgb(155, 130, 255));
    }
}
