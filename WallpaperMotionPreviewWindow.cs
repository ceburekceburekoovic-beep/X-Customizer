using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Media.Animation;

namespace XCustomizer;

/// <summary>Lightweight motion preview only; does not replace the Windows desktop wallpaper host.</summary>
public sealed class WallpaperMotionPreviewWindow : Window
{
    public WallpaperMotionPreviewWindow(string imagePath, int strength, int speed)
    {
        Title = "X-Customizer — предпросмотр движения";
        Width = 1100; Height = 680; MinWidth = 640; MinHeight = 420;
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        Background = new SolidColorBrush(Color.FromRgb(8, 11, 17));
        var image = new Image
        {
            Source = new BitmapImage(new Uri(imagePath, UriKind.Absolute)),
            Stretch = Stretch.UniformToFill,
            RenderTransformOrigin = new Point(.5, .5),
            IsHitTestVisible = false
        };
        int level = Math.Clamp(strength, 0, 100);
        int pace = Math.Clamp(speed, 1, 100);
        double zoom = 1.0 + level / 100d * .12;
        double drift = level / 100d * 24;
        double duration = 90d - pace / 100d * 65d;
        var scale = new ScaleTransform(1, 1);
        var translate = new TranslateTransform();
        var group = new TransformGroup();
        group.Children.Add(scale); group.Children.Add(translate);
        image.RenderTransform = group;
        var easing = new SineEase { EasingMode = EasingMode.EaseInOut };
        var scaleAnimation = new DoubleAnimation(1, zoom, TimeSpan.FromSeconds(duration))
        { AutoReverse = true, RepeatBehavior = RepeatBehavior.Forever, EasingFunction = easing };
        var xAnimation = new DoubleAnimation(-drift, drift, TimeSpan.FromSeconds(duration))
        { AutoReverse = true, RepeatBehavior = RepeatBehavior.Forever, EasingFunction = easing };
        var yAnimation = new DoubleAnimation(drift * .45, -drift * .45, TimeSpan.FromSeconds(duration * 1.15))
        { AutoReverse = true, RepeatBehavior = RepeatBehavior.Forever, EasingFunction = easing };
        scale.BeginAnimation(ScaleTransform.ScaleXProperty, scaleAnimation);
        scale.BeginAnimation(ScaleTransform.ScaleYProperty, scaleAnimation);
        translate.BeginAnimation(TranslateTransform.XProperty, xAnimation);
        translate.BeginAnimation(TranslateTransform.YProperty, yAnimation);
        var caption = new Border
        {
            Background = new SolidColorBrush(Color.FromArgb(190, 10, 14, 22)),
            CornerRadius = new CornerRadius(10), Padding = new Thickness(14),
            HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom,
            Margin = new Thickness(18),
            Child = new TextBlock { Text = "ПРЕДПРОСМОТР · Плавное движение · Закрой окно, чтобы остановить анимацию", Foreground = Brushes.White, FontSize = 12 }
        };
        var grid = new Grid { ClipToBounds = true };
        grid.Children.Add(image); grid.Children.Add(caption); Content = grid;
        Closed += (_, _) =>
        {
            scale.BeginAnimation(ScaleTransform.ScaleXProperty, null);
            scale.BeginAnimation(ScaleTransform.ScaleYProperty, null);
            translate.BeginAnimation(TranslateTransform.XProperty, null);
            translate.BeginAnimation(TranslateTransform.YProperty, null);
        };
    }
}
