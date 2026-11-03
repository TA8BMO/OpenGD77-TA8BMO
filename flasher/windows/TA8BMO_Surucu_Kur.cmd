<# : batch part, PowerShell sees this as a comment
@echo off
rem TA8BMO OpenGD77 - radio USB driver helper for the web firmware loader.
rem Switches ONLY the radio in loader mode (USB 0483:DF11) to Windows' own WinUSB driver,
rem or back to ST's STTub30 driver. Usage: double-click.  "/check" only reports, changes nothing.
if /i "%~1"=="/check" goto run
rem No ( ) block here: a download named "... (1).cmd" would break it.
net session >nul 2>&1
if not errorlevel 1 goto run
powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b
:run
powershell -NoProfile -ExecutionPolicy Bypass -Command "& ([ScriptBlock]::Create((Get-Content -LiteralPath '%~f0' -Raw -Encoding UTF8))) '%~1'"
exit /b
#>

param([string]$Mode = '')
$ErrorActionPreference = 'Stop'
try { [Console]::OutputEncoding = [Text.Encoding]::UTF8 } catch { }

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class TytDriver
{
    const uint DIGCF_PRESENT = 0x2, DIGCF_ALLCLASSES = 0x4;
    const uint SPDIT_CLASSDRIVER = 1, SPDIT_COMPATDRIVER = 2;
    const uint DI_ENUMSINGLEINF = 0x00010000;
    const uint DI_FLAGSEX_ALLOWEXCLUDEDDRVS = 0x00000800;
    const uint SPDRP_SERVICE = 0x4, SPDRP_CLASSGUID = 0x8;
    const int ERROR_NO_MORE_ITEMS = 259;
    // "USB devices" class of winusb.inf; Windows only offers WinUSB to devices of this class.
    const string GUID_USBDEVICE = "{88bae032-5a81-49f0-bc3d-a4ff138216d6}";
    public const string IdPrefix = @"USB\VID_0483&PID_DF11\";

    [StructLayout(LayoutKind.Sequential)]
    public struct SP_DEVINFO_DATA { public uint cbSize; public Guid ClassGuid; public uint DevInst; public IntPtr Reserved; }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct SP_DEVINSTALL_PARAMS
    {
        public uint cbSize; public uint Flags; public uint FlagsEx; public IntPtr hwndParent;
        public IntPtr InstallMsgHandler; public IntPtr InstallMsgHandlerContext; public IntPtr FileQueue;
        public UIntPtr ClassInstallReserved; public uint Reserved;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string DriverPath;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct SP_DRVINFO_DATA
    {
        public uint cbSize; public uint DriverType; public UIntPtr Reserved;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string Description;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string MfgName;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string ProviderName;
        public long DriverDate; public ulong DriverVersion;
    }

    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr SetupDiGetClassDevsW(IntPtr classGuid, string enumerator, IntPtr hwnd, uint flags);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern IntPtr SetupDiCreateDeviceInfoList(ref Guid classGuid, IntPtr hwnd);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern bool SetupDiDestroyDeviceInfoList(IntPtr set);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiSetDeviceRegistryPropertyW(IntPtr set, ref SP_DEVINFO_DATA data, uint prop, byte[] buf, int size);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiGetDeviceInstallParamsW(IntPtr set, IntPtr data, ref SP_DEVINSTALL_PARAMS p);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiSetDeviceInstallParamsW(IntPtr set, IntPtr data, ref SP_DEVINSTALL_PARAMS p);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern bool SetupDiBuildDriverInfoList(IntPtr set, IntPtr data, uint type);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiEnumDriverInfoW(IntPtr set, IntPtr data, uint type, uint index, ref SP_DRVINFO_DATA drv);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern bool SetupDiEnumDeviceInfo(IntPtr set, uint index, ref SP_DEVINFO_DATA data);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiGetDeviceInstanceIdW(IntPtr set, ref SP_DEVINFO_DATA data, StringBuilder id, int size, out int required);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiGetDeviceRegistryPropertyW(IntPtr set, ref SP_DEVINFO_DATA data, uint prop, out uint regType, byte[] buf, int size, out int required);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiGetDeviceInstallParamsW(IntPtr set, ref SP_DEVINFO_DATA data, ref SP_DEVINSTALL_PARAMS p);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiSetDeviceInstallParamsW(IntPtr set, ref SP_DEVINFO_DATA data, ref SP_DEVINSTALL_PARAMS p);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern bool SetupDiBuildDriverInfoList(IntPtr set, ref SP_DEVINFO_DATA data, uint type);
    [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SetupDiEnumDriverInfoW(IntPtr set, ref SP_DEVINFO_DATA data, uint type, uint index, ref SP_DRVINFO_DATA drv);
    [DllImport("newdev.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool DiInstallDevice(IntPtr hwnd, IntPtr set, ref SP_DEVINFO_DATA data, ref SP_DRVINFO_DATA drv, uint flags, out bool needReboot);

    static Exception Fail(string what) { return new Exception(what + " (Win32 " + Marshal.GetLastWin32Error() + ")"); }

    // Opens the one radio in loader mode; throws "notFound" / "multiple" otherwise.
    static IntPtr OpenRadio(out SP_DEVINFO_DATA radio, out string instanceId)
    {
        IntPtr set = SetupDiGetClassDevsW(IntPtr.Zero, "USB", IntPtr.Zero, DIGCF_PRESENT | DIGCF_ALLCLASSES);
        if (set == new IntPtr(-1)) throw Fail("SetupDiGetClassDevs");
        radio = new SP_DEVINFO_DATA();
        instanceId = null;
        int found = 0;
        var data = new SP_DEVINFO_DATA { cbSize = (uint)Marshal.SizeOf(typeof(SP_DEVINFO_DATA)) };
        for (uint i = 0; SetupDiEnumDeviceInfo(set, i, ref data); i++)
        {
            var sb = new StringBuilder(512);
            int req;
            if (!SetupDiGetDeviceInstanceIdW(set, ref data, sb, sb.Capacity, out req)) continue;
            if (!sb.ToString().StartsWith(IdPrefix, StringComparison.OrdinalIgnoreCase)) continue;
            found++;
            radio = data;
            instanceId = sb.ToString();
        }
        if (found != 1)
        {
            SetupDiDestroyDeviceInfoList(set);
            throw new Exception(found == 0 ? "notFound" : "multiple");
        }
        return set;
    }

    static string Service(IntPtr set, ref SP_DEVINFO_DATA d)
    {
        var buf = new byte[512];
        uint type; int req;
        if (!SetupDiGetDeviceRegistryPropertyW(set, ref d, SPDRP_SERVICE, out type, buf, buf.Length, out req)) return "";
        return Encoding.Unicode.GetString(buf, 0, Math.Max(0, req)).TrimEnd('\0');
    }

    static List<SP_DRVINFO_DATA> Drivers(IntPtr set, ref SP_DEVINFO_DATA d, uint type)
    {
        if (!SetupDiBuildDriverInfoList(set, ref d, type)) throw Fail("SetupDiBuildDriverInfoList");
        var list = new List<SP_DRVINFO_DATA>();
        var drv = new SP_DRVINFO_DATA { cbSize = (uint)Marshal.SizeOf(typeof(SP_DRVINFO_DATA)) };
        for (uint i = 0; SetupDiEnumDriverInfoW(set, ref d, type, i, ref drv); i++) list.Add(drv);
        if (list.Count == 0 && Marshal.GetLastWin32Error() != ERROR_NO_MORE_ITEMS) throw Fail("SetupDiEnumDriverInfo");
        return list;
    }

    static SP_DEVINSTALL_PARAMS WinUsbOnly(SP_DEVINSTALL_PARAMS p)
    {
        p.Flags |= DI_ENUMSINGLEINF;
        p.FlagsEx |= DI_FLAGSEX_ALLOWEXCLUDEDDRVS;
        p.DriverPath = Environment.ExpandEnvironmentVariables(@"%SystemRoot%\INF\winusb.inf");
        return p;
    }

    // The node is called "WinUsb Device" in English and translated elsewhere ("WinUsb Aygıtı").
    static bool IsWinUsb(SP_DRVINFO_DATA drv) { return drv.Description.StartsWith("WinUsb", StringComparison.OrdinalIgnoreCase); }

    // Windows' own Microsoft-signed WinUSB driver from %SystemRoot%\INF\winusb.inf,
    // offered only once the radio is in the USB devices class.
    static SP_DRVINFO_DATA? FindWinUsb(IntPtr set, ref SP_DEVINFO_DATA d)
    {
        var p = new SP_DEVINSTALL_PARAMS { cbSize = (uint)Marshal.SizeOf(typeof(SP_DEVINSTALL_PARAMS)) };
        if (!SetupDiGetDeviceInstallParamsW(set, ref d, ref p)) throw Fail("SetupDiGetDeviceInstallParams");
        p = WinUsbOnly(p);
        if (!SetupDiSetDeviceInstallParamsW(set, ref d, ref p)) throw Fail("SetupDiSetDeviceInstallParams");
        foreach (var drv in Drivers(set, ref d, SPDIT_CLASSDRIVER))
            if (IsWinUsb(drv)) return drv;
        return null;
    }

    // Read-only: is WinUSB offered for the USB devices class on this PC? Returns its provider or "".
    static string WinUsbOffered()
    {
        var g = new Guid(GUID_USBDEVICE);
        IntPtr set = SetupDiCreateDeviceInfoList(ref g, IntPtr.Zero);
        if (set == new IntPtr(-1)) throw Fail("SetupDiCreateDeviceInfoList");
        try
        {
            var p = new SP_DEVINSTALL_PARAMS { cbSize = (uint)Marshal.SizeOf(typeof(SP_DEVINSTALL_PARAMS)) };
            if (!SetupDiGetDeviceInstallParamsW(set, IntPtr.Zero, ref p)) throw Fail("SetupDiGetDeviceInstallParams");
            p = WinUsbOnly(p);
            if (!SetupDiSetDeviceInstallParamsW(set, IntPtr.Zero, ref p)) throw Fail("SetupDiSetDeviceInstallParams");
            if (!SetupDiBuildDriverInfoList(set, IntPtr.Zero, SPDIT_CLASSDRIVER)) throw Fail("SetupDiBuildDriverInfoList");
            var drv = new SP_DRVINFO_DATA { cbSize = (uint)Marshal.SizeOf(typeof(SP_DRVINFO_DATA)) };
            for (uint i = 0; SetupDiEnumDriverInfoW(set, IntPtr.Zero, SPDIT_CLASSDRIVER, i, ref drv); i++)
                if (IsWinUsb(drv)) return drv.ProviderName;
            return "";
        }
        finally { SetupDiDestroyDeviceInfoList(set); }
    }

    static void SetClass(IntPtr set, ref SP_DEVINFO_DATA d, string guid)
    {
        byte[] value = Encoding.Unicode.GetBytes(guid + "\0");
        if (!SetupDiSetDeviceRegistryPropertyW(set, ref d, SPDRP_CLASSGUID, value, value.Length)) throw Fail("SetClassGuid");
    }

    static bool InstallNode(IntPtr set, ref SP_DEVINFO_DATA d, SP_DRVINFO_DATA node)
    {
        bool reboot;
        if (!DiInstallDevice(IntPtr.Zero, set, ref d, ref node, 0, out reboot)) throw Fail("DiInstallDevice");
        return reboot;
    }

    // ST's STTub30 driver, if it is still in the driver store (it matches the radio's hardware ID).
    static SP_DRVINFO_DATA? FindSt(IntPtr set, ref SP_DEVINFO_DATA d)
    {
        foreach (var drv in Drivers(set, ref d, SPDIT_COMPATDRIVER))
            if (drv.ProviderName.IndexOf("STMicro", StringComparison.OrdinalIgnoreCase) >= 0) return drv;
        return null;
    }

    // Reports without changing anything: instance ID, current service, WinUSB and ST driver providers found.
    public static string[] Check()
    {
        SP_DEVINFO_DATA d; string id;
        IntPtr set = OpenRadio(out d, out id);
        try
        {
            var st = FindSt(set, ref d);
            return new[] { id, Service(set, ref d), WinUsbOffered(), st.HasValue ? st.Value.ProviderName : "" };
        }
        finally { SetupDiDestroyDeviceInfoList(set); }
    }

    // Back to ST's driver; also used to recover when the WinUSB install fails half way.
    public static bool InstallSt()
    {
        SP_DEVINFO_DATA d; string id;
        IntPtr set = OpenRadio(out d, out id);
        try
        {
            var st = FindSt(set, ref d);
            if (!st.HasValue) throw new Exception("noSt");
            return InstallNode(set, ref d, st.Value);
        }
        finally { SetupDiDestroyDeviceInfoList(set); }
    }

    public static bool InstallWinUsb()
    {
        if (WinUsbOffered() == "") throw new Exception("noWinUsb");
        SP_DEVINFO_DATA d; string id;
        IntPtr set = OpenRadio(out d, out id);
        try { SetClass(set, ref d, GUID_USBDEVICE); }
        finally { SetupDiDestroyDeviceInfoList(set); }

        try
        {
            // Reopen so the radio is seen in its new class.
            set = OpenRadio(out d, out id);
            try
            {
                var w = FindWinUsb(set, ref d);
                if (!w.HasValue) throw new Exception("noWinUsb");
                return InstallNode(set, ref d, w.Value);
            }
            finally { SetupDiDestroyDeviceInfoList(set); }
        }
        catch
        {
            // Do not leave the radio without a driver.
            try { InstallSt(); } catch { }
            throw;
        }
    }
}
'@

function Say($tr, $en) { Write-Host $tr; Write-Host "  ($en)" -ForegroundColor DarkGray }

function Explain($err) {
    $msg = "$($err.Exception.InnerException.Message) $($err.Exception.Message)"
    switch -Wildcard ($msg) {
        '*notFound*' { Say 'Telsiz bulunamadı. Telsizi kapatın, kabloyu takın, PTT ile üst yan tuşu basılı tutarak açın ve tekrar deneyin.' 'Radio not found. Put it in loader mode (PTT + top side key while turning on) and try again.'; return }
        '*multiple*' { Say 'Birden fazla telsiz bulundu. Yalnızca bir telsiz takılı olsun.' 'More than one radio found. Connect only one.'; return }
        '*noWinUsb*' { Say 'Windows''un WinUSB sürücüsü bulunamadı.' 'Windows'' WinUSB driver was not found.'; return }
        '*noSt*'     { Say 'Eski ST sürücüsü bu bilgisayarda yok; resmi masaüstü yükleyicisini yeniden kurun.' 'The old ST driver is not on this PC; reinstall the official desktop loader.'; return }
    }
    Say "Hata: $msg" "Error: $msg"
}

function Finish { if ($Mode -ne '/check') { Write-Host ''; Read-Host 'Kapatmak için Enter (Press Enter to close)' | Out-Null } }

Write-Host ''
Write-Host 'TA8BMO OpenGD77 - Telsiz USB sürücü aracı (radio USB driver tool)' -ForegroundColor Cyan
Write-Host ''

if (-not [Environment]::Is64BitProcess -and [Environment]::Is64BitOperatingSystem) {
    Say 'Lütfen dosyayı doğrudan çift tıklayarak açın.' 'Please open the file by double-clicking it.'
    Finish; exit 1
}

try { $info = [TytDriver]::Check() } catch { Explain $_; Finish; exit 1 }
$id, $service, $winusb, $st = $info
Say "Telsiz bulundu: $id" "Radio found: $id"
Say "Şu anki sürücü: $service" "Current driver: $service"

if ($Mode -eq '/check') {
    Write-Host "WinUSB driver offered by: $(if ($winusb) { $winusb } else { 'NOT FOUND' })"
    Write-Host "ST driver offered by:     $(if ($st) { $st } else { 'NOT FOUND' })"
    exit 0
}

Write-Host ''
Write-Host '  1) Web yükleyici için hazırla: WinUSB kur (önerilen)   [Prepare for the web loader: install WinUSB]'
Write-Host '  2) Eski masaüstü yükleyiciye dön: ST sürücüsü          [Back to the desktop loader: ST driver]'
Write-Host '  Q) Çık                                                 [Quit]'
$choice = Read-Host 'Seçim / Choice [1]'
if ($choice -eq '') { $choice = '1' }

$target = switch ($choice.ToUpper()) { '1' { 'winusb' } '2' { 'st' } default { $null } }
if (-not $target) { exit 0 }
if ($target -eq 'winusb' -and $service -ieq 'WinUSB') { Say 'Telsiz zaten WinUSB sürücüsünde, değişiklik gerekmiyor.' 'The radio already uses WinUSB, nothing to do.'; Finish; exit 0 }
if ($target -eq 'st' -and $service -ieq 'STTub30') { Say 'Telsiz zaten ST sürücüsünde, değişiklik gerekmiyor.' 'The radio already uses the ST driver, nothing to do.'; Finish; exit 0 }

Say 'Sürücü kuruluyor, lütfen bekleyin…' 'Installing the driver, please wait…'
try {
    $reboot = if ($target -eq 'winusb') { [TytDriver]::InstallWinUsb() } else { [TytDriver]::InstallSt() }
} catch { Explain $_; Finish; exit 1 }

if ($target -eq 'winusb') {
    Say 'Tamam. Tarayıcıda sayfayı yenileyip "Telsizi bağla"ya basın.' 'Done. Reload the page in the browser and press "Connect radio".'
} else {
    Say 'Tamam. Telsiz yeniden eski masaüstü yükleyicisiyle kullanılabilir.' 'Done. The radio works with the old desktop loader again.'
}
if ($reboot) { Say 'Windows yeniden başlatma istiyor.' 'Windows asks for a restart.' }
Finish
