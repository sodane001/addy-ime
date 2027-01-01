using System;
using System.Runtime.InteropServices;

namespace AddyIME.App.Models;

public static class TipRegistrar
{
    public const string AddyLayoutTip =
        "0411:{8F3A4C21-7D5E-4B9A-9E12-4C8B1D6A0100}{8F3A4C21-7D5E-4B9A-9E12-4C8B1D6A0101}";

    private const uint ILOT_UNINSTALL = 0x00000001;

    [DllImport("input.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool InstallLayoutOrTip(string psz, uint dwFlags);

    public static bool RegisterForCurrentUser()
    {
        try
        {
            return InstallLayoutOrTip(AddyLayoutTip, 0);
        }
        catch
        {
            return false;
        }
    }

    public static bool UnregisterForCurrentUser()
    {
        try
        {
            return InstallLayoutOrTip(AddyLayoutTip, ILOT_UNINSTALL);
        }
        catch
        {
            return false;
        }
    }
}
