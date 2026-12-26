using System.IO;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace XCustomizer.Services;

public sealed record WallpaperMood(Color Accent, string ParticleStyle, string MoodName, string RecommendedTheme);

/// <summary>Small offline image sampler. It derives an accent and ambient effect style from the active wallpaper.</summary>
public static class WallpaperMoodAnalyzer
{
    public static WallpaperMood Analyze(string? imagePath)
    {
        string name = Path.GetFileNameWithoutExtension(imagePath ?? string.Empty).ToLowerInvariant();
        string style = name.Contains("snow") || name.Contains("winter") || name.Contains("arctic") || name.Contains("frost")
            ? "Snow"
            : name.Contains("ember") || name.Contains("fire") || name.Contains("autumn") || name.Contains("amber") || name.Contains("desert")
                ? "Embers"
                : name.Contains("aurora") || name.Contains("cosmic") || name.Contains("neon") || name.Contains("ocean") || name.Contains("rain")
                    ? "Aurora"
                    : name.Contains("forest") || name.Contains("garden") || name.Contains("firefly") || name.Contains("meadow")
                        ? "Fireflies" : "Dust";

        Color accent = Color.FromRgb(115, 190, 220);
        if (!string.IsNullOrWhiteSpace(imagePath) && File.Exists(imagePath))
        {
            try
            {
                accent = SampleAccent(imagePath);
                if (style == "Dust") style = InferStyleFromPalette(accent);
            }
            catch { }
        }

        string mood = style switch
        {
            "Snow" => "Холодная атмосфера",
            "Embers" => "Тёплая атмосфера",
            "Aurora" => "Неоновая атмосфера",
            "Fireflies" => "Природная атмосфера",
            _ => "Спокойная атмосфера"
        };
        string theme = style switch
        {
            "Snow" => "Arctic Blue",
            "Embers" => "Amber Dusk",
            "Aurora" => "Violet Pulse",
            "Fireflies" => "Emerald",
            _ => "Crimson Night"
        };
        return new WallpaperMood(accent, style, mood, theme);
    }

    private static string InferStyleFromPalette(Color color)
    {
        double r = color.R / 255.0, g = color.G / 255.0, b = color.B / 255.0;
        double max = Math.Max(r, Math.Max(g, b));
        double min = Math.Min(r, Math.Min(g, b));
        double delta = max - min;
        double saturation = max <= 0 ? 0 : delta / max;
        if (max > .78 && saturation < .28) return "Snow";

        double hue;
        if (delta < .0001) hue = 0;
        else if (max == r) hue = 60 * (((g - b) / delta) % 6);
        else if (max == g) hue = 60 * ((b - r) / delta + 2);
        else hue = 60 * ((r - g) / delta + 4);
        if (hue < 0) hue += 360;

        if (hue >= 18 && hue < 58) return "Embers";
        if (hue >= 75 && hue < 165) return "Fireflies";
        if (hue >= 165 && hue < 275) return "Aurora";
        return "Dust";
    }

    private static Color SampleAccent(string path)
    {
        var bitmap = new BitmapImage();
        bitmap.BeginInit();
        bitmap.UriSource = new Uri(path, UriKind.Absolute);
        bitmap.DecodePixelWidth = 72;
        bitmap.CacheOption = BitmapCacheOption.OnLoad;
        bitmap.EndInit();

        var converted = new FormatConvertedBitmap(bitmap, PixelFormats.Bgra32, null, 0);
        int stride = converted.PixelWidth * 4;
        byte[] pixels = new byte[stride * converted.PixelHeight];
        converted.CopyPixels(pixels, stride, 0);

        double r = 0, g = 0, b = 0, weight = 0;
        for (int y = 0; y < converted.PixelHeight; y += 2)
        for (int x = 0; x < converted.PixelWidth; x += 2)
        {
            int i = y * stride + x * 4;
            double blue = pixels[i], green = pixels[i + 1], red = pixels[i + 2];
            double max = Math.Max(red, Math.Max(green, blue));
            double min = Math.Min(red, Math.Min(green, blue));
            double saturation = max <= 0 ? 0 : (max - min) / max;
            double w = 0.25 + saturation * 1.4;
            r += red * w; g += green * w; b += blue * w; weight += w;
        }

        if (weight <= 0) return Color.FromRgb(115, 190, 220);
        double rr = r / weight, gg = g / weight, bb = b / weight;
        double maxChannel = Math.Max(rr, Math.Max(gg, bb));
        double boost = maxChannel < 145 ? 1.22 : 1.05;
        rr = Math.Clamp(rr * boost, 75, 245);
        gg = Math.Clamp(gg * boost, 75, 245);
        bb = Math.Clamp(bb * boost, 75, 245);
        return Color.FromRgb((byte)rr, (byte)gg, (byte)bb);
    }
}
