using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;

namespace XCustomizer.Services;

/// <summary>Attaches passive WPF layers to the desktop WorkerW behind desktop icons.</summary>
internal static class DesktopLayerHost
{
    private delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    private const int GwlStyle = -16;
    private const int GwlExStyle = -20;
    private const long WsChild = 0x40000000L;
    private const long WsVisible = 0x10000000L;
    private const long WsExToolWindow = 0x00000080L;
    private const long WsExNoActivate = 0x08000000L;
    private const long WsExTransparent = 0x00000020L;
    private const uint SwpNoActivate = 0x0010;
    private const uint SwpShowWindow = 0x0040;
    private const uint SwpFrameChanged = 0x0020;
    private const uint WmWorkerw = 0x052C;
    private const uint SmtoNormal = 0x0000;

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr FindWindow(string? className, string? windowName);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr FindWindowEx(IntPtr parent, IntPtr childAfter, string className, string? windowName);

    [DllImport("user32.dll")]
    private static extern bool EnumWindows(EnumWindowsProc callback, IntPtr lParam);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern IntPtr SendMessageTimeout(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam, uint flags, uint timeout, out IntPtr result);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern IntPtr SetParent(IntPtr child, IntPtr newParent);

    [DllImport("user32.dll")]
    private static extern IntPtr GetParent(IntPtr child);

    [DllImport("user32.dll")]
    private static extern bool IsWindow(IntPtr hWnd);

    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW", SetLastError = true)]
    private static extern IntPtr GetWindowLongPtr(IntPtr hWnd, int index);

    [DllImport("user32.dll", EntryPoint = "SetWindowLongPtrW", SetLastError = true)]
    private static extern IntPtr SetWindowLongPtr(IntPtr hWnd, int index, IntPtr value);

    [StructLayout(LayoutKind.Sequential)]
    private struct Rect { public int Left, Top, Right, Bottom; }

    [DllImport("user32.dll")]
    private static extern IntPtr GetForegroundWindow();

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetClassName(IntPtr hWnd, System.Text.StringBuilder className, int maxCount);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool GetWindowRect(IntPtr hWnd, out Rect rect);

    [DllImport("user32.dll")]
    private static extern int GetSystemMetrics(int index);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool SetWindowPos(IntPtr hWnd, IntPtr insertAfter, int x, int y, int width, int height, uint flags);

    public static bool Attach(Window window, bool aboveOtherLayers, out string error)
    {
        return AttachHandle(new WindowInteropHelper(window).Handle, aboveOtherLayers, out error);
    }

    public static bool AttachHandle(IntPtr handle, bool aboveOtherLayers, out string error)
    {
        error = string.Empty;
        IntPtr worker = FindDesktopWorker();
        if (worker == IntPtr.Zero)
        {
            error = "Не найден слой рабочего стола Windows (WorkerW). Перезапусти Проводник Windows и попробуй снова.";
            return false;
        }

        if (handle == IntPtr.Zero || !IsWindow(handle))
        {
            error = "Не удалось получить действительное окно визуального слоя.";
            return false;
        }

        SetParent(handle, worker);
        if (GetParent(handle) != worker)
        {
            error = $"Windows не удалось прикрепить слой к рабочему столу (код {Marshal.GetLastWin32Error()}).";
            return false;
        }
        SetWindowLongPtr(handle, GwlStyle, new IntPtr(WsChild | WsVisible));
        long exStyle = GetWindowLongPtr(handle, GwlExStyle).ToInt64();
        exStyle |= WsExToolWindow | WsExNoActivate | WsExTransparent;
        SetWindowLongPtr(handle, GwlExStyle, new IntPtr(exStyle));

        // Span the complete virtual desktop, including displays left/above the primary one.
        int left = GetSystemMetrics(76);   // SM_XVIRTUALSCREEN
        int top = GetSystemMetrics(77);    // SM_YVIRTUALSCREEN
        int width = Math.Max(1, GetSystemMetrics(78));  // SM_CXVIRTUALSCREEN
        int height = Math.Max(1, GetSystemMetrics(79)); // SM_CYVIRTUALSCREEN
        IntPtr zOrder = aboveOtherLayers ? IntPtr.Zero : new IntPtr(1);
        if (!SetWindowPos(handle, zOrder, left, top, width, height, SwpNoActivate | SwpShowWindow | SwpFrameChanged))
        {
            error = $"Windows не смогла разместить визуальный слой (код {Marshal.GetLastWin32Error()}).";
            return false;
        }

        return true;
    }

    /// <summary>Reattaches an existing layer if Explorer recreated the desktop WorkerW.</summary>
    public static bool EnsureAttached(Window window, bool aboveOtherLayers, out string error)
    {
        IntPtr handle = new WindowInteropHelper(window).Handle;
        if (handle == IntPtr.Zero || !IsWindow(handle))
        {
            error = "Окно визуального слоя больше не существует.";
            return false;
        }

        IntPtr parent = GetParent(handle);
        if (parent != IntPtr.Zero && IsWindow(parent))
        {
            var className = new System.Text.StringBuilder(128);
            GetClassName(parent, className, className.Capacity);
            if (className.ToString() == "WorkerW")
            {
                error = string.Empty;
                return true;
            }
        }

        return Attach(window, aboveOtherLayers, out error);
    }

    public static bool EnsureAttached(IntPtr handle, bool aboveOtherLayers, out string error)
    {
        if (handle == IntPtr.Zero || !IsWindow(handle))
        {
            error = "Окно внешнего 3D-движка больше не существует.";
            return false;
        }

        IntPtr parent = GetParent(handle);
        if (parent != IntPtr.Zero && IsWindow(parent))
        {
            var className = new System.Text.StringBuilder(128);
            GetClassName(parent, className, className.Capacity);
            if (className.ToString() == "WorkerW")
            {
                error = string.Empty;
                return true;
            }
        }

        return AttachHandle(handle, aboveOtherLayers, out error);
    }

    public static bool IsFullscreenForeground()
    {
        IntPtr foreground = GetForegroundWindow();
        if (foreground == IntPtr.Zero) return false;

        // Explorer's desktop surface fills the screen. Treating it as a fullscreen
        // application caused effects to freeze as soon as the user clicked the desktop.
        var className = new System.Text.StringBuilder(128);
        GetClassName(foreground, className, className.Capacity);
        string shellClass = className.ToString();
        if (shellClass is "Progman" or "WorkerW" or "Shell_TrayWnd"
            or "Shell_SecondaryTrayWnd" or "SHELLDLL_DefView" or "CabinetWClass" or "ExploreWClass")
            return false;

        if (!GetWindowRect(foreground, out Rect rect)) return false;
        int screenWidth = GetSystemMetrics(0);
        int screenHeight = GetSystemMetrics(1);
        return rect.Left <= 0 && rect.Top <= 0 && rect.Right >= screenWidth - 2 && rect.Bottom >= screenHeight - 2;
    }

    private static IntPtr FindDesktopWorker()
    {
        IntPtr progman = FindWindow("Progman", null);
        if (progman != IntPtr.Zero)
        {
            // Different Windows builds respond to different WorkerW creation messages.
            SendMessageTimeout(progman, WmWorkerw, new IntPtr(0xD), new IntPtr(0x1), SmtoNormal, 1000, out _);
            SendMessageTimeout(progman, WmWorkerw, IntPtr.Zero, IntPtr.Zero, SmtoNormal, 1000, out _);
        }

        IntPtr result = IntPtr.Zero;
        EnumWindows((top, _) =>
        {
            IntPtr shellView = FindWindowEx(top, IntPtr.Zero, "SHELLDLL_DefView", null);
            if (shellView == IntPtr.Zero) return true;
            result = FindWindowEx(IntPtr.Zero, top, "WorkerW", null);
            return false;
        }, IntPtr.Zero);

        return result;
    }
}
