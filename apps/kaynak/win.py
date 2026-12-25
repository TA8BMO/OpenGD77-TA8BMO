# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""What the application needs from Windows, with ctypes only: secrets for this user, one copy at a time, children that end with
it, the window (Edge or Chrome without its bars), the sign beside the clock."""
import ctypes as C, os, subprocess, threading
from ctypes import wintypes as W

# 0x800: from the system's own folder, not one lying beside the program in Downloads
k32, u32, sh32, c32 = (C.WinDLL(n, use_last_error=True, winmode=0x800) for n in ('kernel32.dll', 'user32.dll', 'shell32.dll', 'crypt32.dll'))
k32.CreateMutexW.restype = k32.CreateJobObjectW.restype = k32.OpenProcess.restype = W.HANDLE
k32.GetModuleHandleW.restype = W.HMODULE; k32.GetModuleHandleW.argtypes = [W.LPCWSTR]
k32.LocalFree.argtypes = [C.c_void_p]


class Blob(C.Structure):
    _fields_ = [('n', W.DWORD), ('p', C.POINTER(C.c_char))]


def _dpapi(fn, data):
    buf = C.create_string_buffer(data, len(data)); a = Blob(len(data), C.cast(buf, C.POINTER(C.c_char))); b = Blob()
    if not fn(C.byref(a), None, None, None, None, 1, C.byref(b)): # 1: no questions to the user
        raise OSError(C.get_last_error())
    out = C.string_at(b.p, b.n); k32.LocalFree(b.p)
    return out


def protect(data): return _dpapi(c32.CryptProtectData, data)
def unprotect(data): return _dpapi(c32.CryptUnprotectData, data)


def only_copy(name):
    """True: this is the first one running. The handle is kept until the process ends."""
    only_copy.handle = k32.CreateMutexW(None, False, name)
    return C.get_last_error() != 183


def only_copy_end():
    """Another one may start now."""
    k32.CloseHandle(W.HANDLE(only_copy.handle))


def fine_clock():
    """Waiting of 20 ms is 20 ms and not 15 or 31: the talk goes to the radio on it."""
    try: C.WinDLL('winmm.dll', winmode=0x800).timeBeginPeriod(1)
    except OSError: pass


def open_page(url):
    """A page of the web, in the browser the user has chosen."""
    sh32.ShellExecuteW.argtypes = [W.HWND, W.LPCWSTR, W.LPCWSTR, W.LPCWSTR, W.LPCWSTR, C.c_int]
    sh32.ShellExecuteW(None, 'open', url, None, None, 1)


def ui_language():
    return 'tr' if (k32.GetUserDefaultUILanguage() & 0x3FF) == 0x1F else 'en'


def stay_awake(on):
    """The computer does not go to sleep; the screen may. For the thread that calls it."""
    k32.SetThreadExecutionState(0x80000000 | (1 if on else 0))


class _Limits(C.Structure):
    _fields_ = [('a', C.c_int64 * 2), ('flags', W.DWORD), ('b', C.c_size_t * 2), ('c', W.DWORD), ('d', C.c_size_t), ('e', W.DWORD * 2), ('io', C.c_uint64 * 6), ('f', C.c_size_t * 4)]


def job():
    """Processes put into it end when this one does, however it ends."""
    h = k32.CreateJobObjectW(None, None); lim = _Limits(); lim.flags = 0x2000
    k32.SetInformationJobObject.argtypes = [W.HANDLE, C.c_int, C.c_void_p, W.DWORD]
    k32.AssignProcessToJobObject.argtypes = [W.HANDLE, W.HANDLE]
    if not k32.SetInformationJobObject(h, 9, C.byref(lim), C.sizeof(lim)):
        return lambda pid: False
    def add(pid):
        p = k32.OpenProcess(0x0101, False, pid)
        ok = bool(p and k32.AssignProcessToJobObject(h, p))
        if p: k32.CloseHandle(W.HANDLE(p))
        return ok
    return add


def browser():
    roots = [os.environ.get(k) for k in ('ProgramFiles(x86)', 'ProgramFiles', 'LOCALAPPDATA')]
    for tail in (r'Microsoft\Edge\Application\msedge.exe', r'Google\Chrome\Application\chrome.exe'):
        for r in roots:
            if r and os.path.exists(os.path.join(r, tail)):
                return os.path.join(r, tail)
    return None


def open_window(url, profile, size=(1200, 800)):
    exe = browser()
    if exe is None:
        import webbrowser
        return webbrowser.open(url)
    subprocess.Popen([exe, '--app=' + url, '--user-data-dir=' + profile, '--window-size=%d,%d' % size, '--no-first-run', '--no-default-browser-check', '--disable-sync',
                      '--autoplay-policy=no-user-gesture-required'], close_fds=True)
    return True


def show_window(title):
    """Brings our window to the front; False: there is none."""
    found = []
    @C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def each(h, _):
        cls = C.create_unicode_buffer(64); txt = C.create_unicode_buffer(200)
        u32.GetClassNameW(h, cls, 64); u32.GetWindowTextW(h, txt, 200)
        if cls.value.startswith('Chrome_WidgetWin') and txt.value == title and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(each, 0)
    if not found:
        return False
    u32.ShowWindow(W.HWND(found[0]), 9); u32.SetForegroundWindow(W.HWND(found[0]))
    return True


# ---- the sign beside the clock
LRESULT = C.c_ssize_t
WNDPROC = C.WINFUNCTYPE(LRESULT, W.HWND, W.UINT, W.WPARAM, W.LPARAM)


class _Wc(C.Structure):
    _fields_ = [('style', W.UINT), ('proc', WNDPROC), ('a', C.c_int), ('b', C.c_int), ('inst', W.HINSTANCE), ('icon', W.HICON), ('cur', W.HANDLE), ('br', W.HANDLE), ('menu', W.LPCWSTR), ('name', W.LPCWSTR)]


class _Nid(C.Structure):
    _fields_ = [('size', W.DWORD), ('hwnd', W.HWND), ('id', W.UINT), ('flags', W.UINT), ('msg', W.UINT), ('icon', W.HICON), ('tip', W.WCHAR * 128), ('state', W.DWORD), ('mask', W.DWORD),
                ('info', W.WCHAR * 256), ('ver', W.UINT), ('title', W.WCHAR * 64), ('iflags', W.DWORD), ('guid', C.c_byte * 16), ('balloon', W.HICON)]


class Tray:
    """In a thread of its own. menu: a function giving [(text, what)], what is called in that thread."""
    def __init__(self, icon, tip, on_open, menu):
        self.iconPath, self.tip, self.on_open, self.menu = icon, tip, on_open, menu
        self.hwnd = None; self.ready = threading.Event()
        threading.Thread(target=self._run, daemon=True).start()

    def _nid(self, flags):
        n = _Nid(); n.size = C.sizeof(_Nid); n.hwnd = self.hwnd; n.id = 1; n.flags = flags; n.msg = 0x0401; n.icon = self.icon; n.tip = self.tip[:127]
        return n

    def _run(self):
        u32.DefWindowProcW.restype = LRESULT; u32.DefWindowProcW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
        u32.CreateWindowExW.restype = W.HWND; u32.LoadImageW.restype = W.HANDLE; u32.CreatePopupMenu.restype = W.HMENU
        u32.CreateWindowExW.argtypes = [W.DWORD, W.LPCWSTR, W.LPCWSTR, W.DWORD, C.c_int, C.c_int, C.c_int, C.c_int, W.HWND, W.HMENU, W.HINSTANCE, C.c_void_p]
        u32.LoadImageW.argtypes = [W.HINSTANCE, W.LPCWSTR, W.UINT, C.c_int, C.c_int, W.UINT]
        u32.AppendMenuW.argtypes = [W.HMENU, W.UINT, C.c_size_t, W.LPCWSTR]
        u32.TrackPopupMenu.argtypes = [W.HMENU, W.UINT, C.c_int, C.c_int, C.c_int, W.HWND, C.c_void_p]
        sh32.Shell_NotifyIconW.argtypes = [W.DWORD, C.POINTER(_Nid)]
        inst = k32.GetModuleHandleW(None); restarted = u32.RegisterWindowMessageW('TaskbarCreated')

        def proc(h, m, w, l):
            if m == 0x0401 and (l & 0xFFFF) in (0x0202, 0x0203):
                self.on_open(); return 0
            if m == 0x0401 and (l & 0xFFFF) == 0x0205:
                self._popup(); return 0
            if m == restarted:
                sh32.Shell_NotifyIconW(0, C.byref(self._nid(7)))
            if m == 0x0010:
                sh32.Shell_NotifyIconW(2, C.byref(self._nid(0))); u32.PostQuitMessage(0); return 0
            return u32.DefWindowProcW(h, m, w, l)
        self.proc = WNDPROC(proc)
        wc = _Wc(proc=self.proc, inst=inst, name='TA8BMOTray'); u32.RegisterClassW(C.byref(wc))
        self.hwnd = u32.CreateWindowExW(0, 'TA8BMOTray', 'TA8BMO', 0, 0, 0, 0, 0, None, None, inst, None)
        self.icon = u32.LoadImageW(None, self.iconPath, 1, u32.GetSystemMetrics(49), u32.GetSystemMetrics(50), 0x10)
        self.ok = bool(sh32.Shell_NotifyIconW(0, C.byref(self._nid(7)))); self.ready.set()
        msg = W.MSG()
        while u32.GetMessageW(C.byref(msg), None, 0, 0) > 0:
            u32.TranslateMessage(C.byref(msg)); u32.DispatchMessageW(C.byref(msg))

    def _popup(self):
        items = self.menu(); m = u32.CreatePopupMenu()
        for i, (text, _) in enumerate(items): u32.AppendMenuW(m, 0, i + 1, text)
        p = W.POINT(); u32.GetCursorPos(C.byref(p)); u32.SetForegroundWindow(self.hwnd)
        n = u32.TrackPopupMenu(m, 0x0100 | 0x0020, p.x, p.y, 0, self.hwnd, None); u32.DestroyMenu(m)
        if 0 < n <= len(items): items[n - 1][1]()

    def say(self, title, text):
        if self.ready.wait(3):
            n = self._nid(0x10); n.title = title[:63]; n.info = text[:255]; n.iflags = 4; n.balloon = self.icon
            sh32.Shell_NotifyIconW(1, C.byref(n))

    def close(self):
        if self.ready.wait(3): u32.PostMessageW(self.hwnd, 0x0010, 0, 0); 
