using System;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Microsoft.Win32;

namespace AddyIME.App.Models;

public static class ThemeManager
{
    private const int DWMWA_USE_IMMERSIVE_DARK_MODE = 20;

    [DllImport("dwmapi.dll", PreserveSig = true)]
    private static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int attrValue, int attrSize);

    public static bool IsCurrentlyDark { get; private set; }

    public static bool IsWindowsDarkMode()
    {
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize");
            var val = key?.GetValue("AppsUseLightTheme");
            if (val is int i) return i == 0;
        }
        catch { }
        return false;
    }

    public static bool ResolveDark(string? themeMode)
    {
        if (string.Equals(themeMode, "dark", StringComparison.OrdinalIgnoreCase)) return true;
        if (string.Equals(themeMode, "light", StringComparison.OrdinalIgnoreCase)) return false;
        return IsWindowsDarkMode();
    }

    public static void ApplyTheme(string? themeMode)
    {
        bool dark = ResolveDark(themeMode);
        IsCurrentlyDark = dark;

        var res = Application.Current.Resources;

        if (dark)
        {
            SetBrush(res, "AddyBgBrush", "#0F172A");
            SetBrush(res, "AddyCardBrush", "#1E293B");
            SetBrush(res, "AddySubCardBrush", "#162032");
            SetBrush(res, "AddyBorderBrush", "#334155");
            SetBrush(res, "AddySlateBrush", "#F1F5F9");
            SetBrush(res, "AddyMutedBrush", "#94A3B8");
            SetBrush(res, "AddyInputBgBrush", "#0F172A");
            SetBrush(res, "AddySecondaryBgBrush", "#1E293B");
            SetBrush(res, "AddySecondaryHoverBrush", "#334155");
            SetBrush(res, "AddyBannerBgBrush", "#172554");
            SetBrush(res, "AddyBannerBorderBrush", "#1D4ED8");
            SetBrush(res, "AddyBannerTitleBrush", "#93C5FD");
            SetBrush(res, "AddyBadgeBgBrush", "#064E3B");
            SetBrush(res, "AddyRowAltBrush", "#162032");
            SetBrush(res, "AddyBlueBrush", "#0EA5E9");
            SetBrush(res, "AddyBlueHoverBrush", "#0284C7");
            SetBrush(res, "AddyGreenBrush", "#10B981");
            SetBrush(res, "AddyGreenHoverBrush", "#059669");
            res["AddyLogoImage"] = new BitmapImage(new Uri("pack://application:,,,/Assets/addy_logo_dark.png"));
        }
        else
        {
            SetBrush(res, "AddyBgBrush", "#F5F8FC");
            SetBrush(res, "AddyCardBrush", "#FFFFFF");
            SetBrush(res, "AddySubCardBrush", "#F8FAFC");
            SetBrush(res, "AddyBorderBrush", "#DCE5F0");
            SetBrush(res, "AddySlateBrush", "#2B3445");
            SetBrush(res, "AddyMutedBrush", "#64748B");
            SetBrush(res, "AddyInputBgBrush", "#FFFFFF");
            SetBrush(res, "AddySecondaryBgBrush", "#FFFFFF");
            SetBrush(res, "AddySecondaryHoverBrush", "#F1F5F9");
            SetBrush(res, "AddyBannerBgBrush", "#EEF7FF");
            SetBrush(res, "AddyBannerBorderBrush", "#B8DCFF");
            SetBrush(res, "AddyBannerTitleBrush", "#005BB5");
            SetBrush(res, "AddyBadgeBgBrush", "#E8F7F0");
            SetBrush(res, "AddyRowAltBrush", "#FAFCFF");
            SetBrush(res, "AddyBlueBrush", "#0078F2");
            SetBrush(res, "AddyBlueHoverBrush", "#0062CC");
            SetBrush(res, "AddyGreenBrush", "#00A86B");
            SetBrush(res, "AddyGreenHoverBrush", "#008F5A");
            res["AddyLogoImage"] = new BitmapImage(new Uri("pack://application:,,,/Assets/addy_logo.png"));
        }

        foreach (Window win in Application.Current.Windows)
        {
            ApplyWindowTitleBar(win, dark);
        }
    }

    public static void ApplyWindowTitleBar(Window win, bool dark)
    {
        try
        {
            var hwnd = new WindowInteropHelper(win).Handle;
            if (hwnd == IntPtr.Zero) return;
            int val = dark ? 1 : 0;
            DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, ref val, sizeof(int));
        }
        catch { }
    }

    private static void SetBrush(ResourceDictionary res, string key, string hex)
    {
        var color = (Color)ColorConverter.ConvertFromString(hex);
        res[key] = new SolidColorBrush(color);
    }
}
