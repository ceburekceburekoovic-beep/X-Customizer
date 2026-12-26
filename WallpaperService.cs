using System.IO;
using System.Runtime.InteropServices;

namespace XCustomizer.Services;

public sealed class WallpaperService
{
    private const uint SpiSetDeskWallpaper = 0x0014;
    private const uint SpifUpdateIniFile = 0x01;
    private const uint SpifSendChange = 0x02;

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool SystemParametersInfo(
        uint uiAction, uint uiParam, string pvParam, uint fWinIni);

    public void SetWallpaper(string path)
    {
        if (!File.Exists(path))
            throw new FileNotFoundException("Р¤Р°Р№Р» РѕР±РѕРµРІ РЅРµ РЅР°Р№РґРµРЅ.", path);

        bool success = SystemParametersInfo(
            SpiSetDeskWallpaper, 0, Path.GetFullPath(path),
            SpifUpdateIniFile | SpifSendChange);

        if (!success)
            throw new InvalidOperationException(
                $"Windows РЅРµ СЃРјРѕРіР»Р° РїСЂРёРјРµРЅРёС‚СЊ РѕР±РѕРё. РљРѕРґ РѕС€РёР±РєРё: {Marshal.GetLastWin32Error()}");
    }
}

