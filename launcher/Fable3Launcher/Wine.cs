using System.Runtime.InteropServices;

namespace Fable3Launcher;

/// <summary>True when this process is running under Wine or Proton.</summary>
public static class Wine
{
    public static bool IsPresent { get; } = Detect();

    private static bool Detect()
    {
        if (!string.IsNullOrEmpty(Environment.GetEnvironmentVariable("WINEPREFIX"))) return true;
        if (!NativeLibrary.TryLoad("ntdll.dll", out nint ntdll)) return false;
        try { return NativeLibrary.TryGetExport(ntdll, "wine_get_version", out _); }
        finally { NativeLibrary.Free(ntdll); }
    }
}
