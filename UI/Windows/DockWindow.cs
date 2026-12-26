using System.Diagnostics;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Effects;

namespace XCustomizer;

public sealed class DockWindow : Window
{
    public DockWindow()
    {
        Title = "X-Customizer Dock";
        Width = 520; Height = 88;
        WindowStyle = WindowStyle.None; ResizeMode = ResizeMode.NoResize;
        AllowsTransparency = true; Background = Brushes.Transparent;
        ShowInTaskbar = false; Topmost = true;
        WindowStartupLocation = WindowStartupLocation.Manual;
        Loaded += (_, _) => PositionDock();
        Content = BuildDock();
    }

    private void PositionDock()
    {
        var area = SystemParameters.WorkArea;
        Left = area.Left + (area.Width - Width) / 2;
        Top = area.Bottom - Height - 14;
    }

    private UIElement BuildDock()
    {
        var shell = new Border
        {
            Background = new SolidColorBrush(Color.FromArgb(238, 18, 24, 35)),
            BorderBrush = new SolidColorBrush(Color.FromArgb(210, 80, 95, 120)),
            BorderThickness = new Thickness(1), CornerRadius = new CornerRadius(22),
            Padding = new Thickness(12, 8, 12, 8),
            Effect = new DropShadowEffect { BlurRadius = 22, ShadowDepth = 4, Opacity = .45 }
        };
        var row = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center };
        Add("▣", "Проводник", () => Launch("explorer.exe"), row);
        Add("🌐", "Браузер", () => Launch("https://www.google.com"), row);
        Add("▤", "Блокнот", () => Launch("notepad.exe"), row);
        Add("⌕", "Калькулятор", () => Launch("calc.exe"), row);
        Add("⚙", "Параметры Windows", () => Launch("ms-settings:"), row);
        Add("✕", "Скрыть док", Close, row);
        shell.Child = row;
        return shell;
    }

    private static void Add(string glyph, string tip, Action action, Panel parent)
    {
        var button = new Button
        {
            Content = glyph, ToolTip = tip, Width = 56, Height = 56, Margin = new Thickness(4, 0, 4, 0),
            FontSize = 25, Foreground = Brushes.White,
            Background = new SolidColorBrush(Color.FromRgb(37, 47, 64)),
            BorderBrush = new SolidColorBrush(Color.FromRgb(65, 80, 105)),
            BorderThickness = new Thickness(1), Cursor = Cursors.Hand
        };
        button.MouseEnter += (_, _) => { button.Background = new SolidColorBrush(Color.FromRgb(180, 52, 68)); button.RenderTransform = new ScaleTransform(1.12, 1.12); };
        button.MouseLeave += (_, _) => { button.Background = new SolidColorBrush(Color.FromRgb(37, 47, 64)); button.RenderTransform = Transform.Identity; };
        button.Click += (_, _) => action();
        parent.Children.Add(button);
    }

    private static void Launch(string target)
    {
        try { Process.Start(new ProcessStartInfo { FileName = target, UseShellExecute = true }); }
        catch (Exception ex) { MessageBox.Show($"Не удалось запустить: {target}\n{ex.Message}", "X-Customizer Dock", MessageBoxButton.OK, MessageBoxImage.Warning); }
    }
}
