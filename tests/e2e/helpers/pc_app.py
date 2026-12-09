"""Windows PC (Aurns.exe) Win32 ctypes / UIA / PE import / CPU-RAM-TCP denetim yardimcisi."""

from __future__ import annotations

import atexit
import ctypes
import ctypes.wintypes as wt
import socket
import struct
import subprocess
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Any

from .sandbox import SandboxEnv

try:
    from PIL import Image  # type: ignore

    HAS_PIL = True
except Exception:
    Image = None
    HAS_PIL = False

try:
    import pywinauto  # type: ignore  # noqa: F401

    HAS_PYWINAUTO = True
except Exception:
    HAS_PYWINAUTO = False

try:
    import psutil  # type: ignore  # noqa: F401

    HAS_PSUTIL = True
except Exception:
    HAS_PSUTIL = False

# Win32 sabitleri
WM_CLOSE = 0x0010
WM_SETTEXT = 0x000C
WM_GETTEXT = 0x000D
WM_GETTEXTLENGTH = 0x000E
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
WM_CHAR = 0x0102
WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202
MK_LBUTTON = 0x0001
VK_RETURN = 0x0D
VK_ESCAPE = 0x1B
PW_RENDERFULLCONTENT = 2

PROCESS_QUERY_INFORMATION = 0x0400
PROCESS_VM_READ = 0x0010
PROCESS_TERMINATE = 0x0001
SYNCHRONIZE = 0x00100000

AF_INET = 2
TCP_TABLE_OWNER_PID_ALL = 5

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
user32 = ctypes.WinDLL("user32", use_last_error=True)
gdi32 = ctypes.WinDLL("gdi32", use_last_error=True)
iphlpapi = ctypes.WinDLL("iphlpapi", use_last_error=True)

# 64-bit guvenli Win32 argtypes / restype
EnumWindowsProc = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)

user32.EnumWindows.argtypes = [EnumWindowsProc, wt.LPARAM]
user32.EnumWindows.restype = wt.BOOL
user32.EnumChildWindows.argtypes = [wt.HWND, EnumWindowsProc, wt.LPARAM]
user32.EnumChildWindows.restype = wt.BOOL
user32.IsWindowVisible.argtypes = [wt.HWND]
user32.IsWindowVisible.restype = wt.BOOL
user32.GetWindowThreadProcessId.argtypes = [wt.HWND, ctypes.POINTER(wt.DWORD)]
user32.GetWindowThreadProcessId.restype = wt.DWORD
user32.GetClassNameW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
user32.GetClassNameW.restype = ctypes.c_int
user32.GetWindowTextLengthW.argtypes = [wt.HWND]
user32.GetWindowTextLengthW.restype = ctypes.c_int
user32.GetWindowTextW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
user32.GetWindowTextW.restype = ctypes.c_int
user32.GetDlgCtrlID.argtypes = [wt.HWND]
user32.GetDlgCtrlID.restype = ctypes.c_int
user32.GetWindowRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
user32.GetWindowRect.restype = wt.BOOL
user32.GetClientRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
user32.GetClientRect.restype = wt.BOOL
user32.SendMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]
user32.SendMessageW.restype = ctypes.c_ssize_t
user32.PostMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]
user32.PostMessageW.restype = wt.BOOL
user32.PrintWindow.argtypes = [wt.HWND, wt.HDC, wt.UINT]
user32.PrintWindow.restype = wt.BOOL
user32.GetDC.argtypes = [wt.HWND]
user32.GetDC.restype = wt.HDC
user32.ReleaseDC.argtypes = [wt.HWND, wt.HDC]
user32.ReleaseDC.restype = ctypes.c_int

gdi32.CreateCompatibleDC.argtypes = [wt.HDC]
gdi32.CreateCompatibleDC.restype = wt.HDC
gdi32.DeleteDC.argtypes = [wt.HDC]
gdi32.DeleteDC.restype = wt.BOOL
gdi32.CreateCompatibleBitmap.argtypes = [wt.HDC, ctypes.c_int, ctypes.c_int]
gdi32.CreateCompatibleBitmap.restype = wt.HBITMAP
gdi32.SelectObject.argtypes = [wt.HDC, wt.HGDIOBJ]
gdi32.SelectObject.restype = wt.HGDIOBJ
gdi32.DeleteObject.argtypes = [wt.HGDIOBJ]
gdi32.DeleteObject.restype = wt.BOOL


class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [
        ("biSize", wt.DWORD),
        ("biWidth", wt.LONG),
        ("biHeight", wt.LONG),
        ("biPlanes", wt.WORD),
        ("biBitCount", wt.WORD),
        ("biCompression", wt.DWORD),
        ("biSizeImage", wt.DWORD),
        ("biXPelsPerMeter", wt.LONG),
        ("biYPelsPerMeter", wt.LONG),
        ("biClrUsed", wt.DWORD),
        ("biClrImportant", wt.DWORD),
    ]


class BITMAPINFO(ctypes.Structure):
    _fields_ = [("bmiHeader", BITMAPINFOHEADER), ("bmiColors", wt.DWORD * 3)]


gdi32.GetDIBits.argtypes = [
    wt.HDC,
    wt.HBITMAP,
    wt.UINT,
    wt.UINT,
    ctypes.c_void_p,
    ctypes.POINTER(BITMAPINFO),
    wt.UINT,
]
gdi32.GetDIBits.restype = ctypes.c_int


class PROCESS_MEMORY_COUNTERS_EX(ctypes.Structure):
    _fields_ = [
        ("cb", wt.DWORD),
        ("PageFaultCount", wt.DWORD),
        ("PeakWorkingSetSize", ctypes.c_size_t),
        ("WorkingSetSize", ctypes.c_size_t),
        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
        ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
        ("PagefileUsage", ctypes.c_size_t),
        ("PeakPagefileUsage", ctypes.c_size_t),
        ("PrivateUsage", ctypes.c_size_t),
    ]


kernel32.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
kernel32.OpenProcess.restype = wt.HANDLE
kernel32.CloseHandle.argtypes = [wt.HANDLE]
kernel32.CloseHandle.restype = wt.BOOL
kernel32.GetProcessTimes.argtypes = [
    wt.HANDLE,
    ctypes.POINTER(wt.FILETIME),
    ctypes.POINTER(wt.FILETIME),
    ctypes.POINTER(wt.FILETIME),
    ctypes.POINTER(wt.FILETIME),
]
kernel32.GetProcessTimes.restype = wt.BOOL
kernel32.K32GetProcessMemoryInfo.argtypes = [
    wt.HANDLE,
    ctypes.POINTER(PROCESS_MEMORY_COUNTERS_EX),
    wt.DWORD,
]
kernel32.K32GetProcessMemoryInfo.restype = wt.BOOL
kernel32.GetActiveProcessorCount.argtypes = [wt.WORD]
kernel32.GetActiveProcessorCount.restype = wt.DWORD

iphlpapi.GetExtendedTcpTable.argtypes = [
    ctypes.c_void_p,
    ctypes.POINTER(wt.DWORD),
    wt.BOOL,
    wt.ULONG,
    wt.DWORD,
    wt.ULONG,
]
iphlpapi.GetExtendedTcpTable.restype = wt.DWORD

_ACTIVE_PROCS: list[subprocess.Popen[bytes]] = []


def _cleanup_orphan_processes() -> None:
    for p in list(_ACTIVE_PROCS):
        try:
            if p.poll() is None:
                p.kill()
                p.wait(timeout=2)
        except Exception:
            pass
    _ACTIVE_PROCS.clear()


atexit.register(_cleanup_orphan_processes)


@dataclass
class WindowInfo:
    hwnd: int
    class_name: str
    title: str
    visible: bool
    rect: tuple[int, int, int, int]
    ctrl_id: int = 0


@dataclass
class IdleStats:
    duration_s: float
    cpu_ms: float
    cpu_pct: float
    working_set_bytes: int
    private_bytes: int
    tcp_connections: list[dict[str, Any]]


def _filetime_to_int(ft: wt.FILETIME) -> int:
    return (int(ft.dwHighDateTime) << 32) | int(ft.dwLowDateTime)


def _get_window_class(hwnd: int) -> str:
    buf = ctypes.create_unicode_buffer(256)
    n = user32.GetClassNameW(hwnd, buf, 256)
    return buf.value[:n] if n > 0 else ""


def _get_window_title(hwnd: int) -> str:
    n = user32.GetWindowTextLengthW(hwnd)
    if n <= 0:
        return ""
    buf = ctypes.create_unicode_buffer(n + 2)
    got = user32.GetWindowTextW(hwnd, buf, n + 2)
    return buf.value[:got]


def list_windows_for_pid(pid: int) -> list[WindowInfo]:
    results: list[WindowInfo] = []

    def _cb(hwnd: int, _lparam: int) -> bool:
        win_pid = wt.DWORD(0)
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(win_pid))
        if win_pid.value == pid:
            r = wt.RECT()
            user32.GetWindowRect(hwnd, ctypes.byref(r))
            results.append(
                WindowInfo(
                    hwnd=int(hwnd),
                    class_name=_get_window_class(hwnd),
                    title=_get_window_title(hwnd),
                    visible=bool(user32.IsWindowVisible(hwnd)),
                    rect=(r.left, r.top, r.right, r.bottom),
                )
            )
        return True

    user32.EnumWindows(EnumWindowsProc(_cb), 0)
    return results


def list_child_windows(parent_hwnd: int) -> list[WindowInfo]:
    results: list[WindowInfo] = []

    def _cb(hwnd: int, _lparam: int) -> bool:
        r = wt.RECT()
        user32.GetWindowRect(hwnd, ctypes.byref(r))
        results.append(
            WindowInfo(
                hwnd=int(hwnd),
                class_name=_get_window_class(hwnd),
                title=_get_window_title(hwnd),
                visible=bool(user32.IsWindowVisible(hwnd)),
                rect=(r.left, r.top, r.right, r.bottom),
                ctrl_id=int(user32.GetDlgCtrlID(hwnd)),
            )
        )
        return True

    user32.EnumChildWindows(parent_hwnd, EnumWindowsProc(_cb), 0)
    return results


def get_process_cpu_times_100ns(pid: int) -> int:
    h = kernel32.OpenProcess(PROCESS_QUERY_INFORMATION, False, pid)
    if not h:
        raise OSError(f"OpenProcess basarisiz (pid={pid}, err={ctypes.get_last_error()})")
    try:
        ct, et, kt, ut = wt.FILETIME(), wt.FILETIME(), wt.FILETIME(), wt.FILETIME()
        if not kernel32.GetProcessTimes(h, ctypes.byref(ct), ctypes.byref(et), ctypes.byref(kt), ctypes.byref(ut)):
            raise OSError(f"GetProcessTimes basarisiz (err={ctypes.get_last_error()})")
        return _filetime_to_int(kt) + _filetime_to_int(ut)
    finally:
        kernel32.CloseHandle(h)


def get_process_memory(pid: int) -> tuple[int, int]:
    h = kernel32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, pid)
    if not h:
        raise OSError(f"OpenProcess(mem) basarisiz (pid={pid}, err={ctypes.get_last_error()})")
    try:
        pmc = PROCESS_MEMORY_COUNTERS_EX()
        pmc.cb = ctypes.sizeof(PROCESS_MEMORY_COUNTERS_EX)
        if not kernel32.K32GetProcessMemoryInfo(h, ctypes.byref(pmc), pmc.cb):
            raise OSError(f"K32GetProcessMemoryInfo basarisiz (err={ctypes.get_last_error()})")
        return int(pmc.WorkingSetSize), int(pmc.PrivateUsage)
    finally:
        kernel32.CloseHandle(h)


def list_tcp_connections_for_pid(pid: int) -> list[dict[str, Any]]:
    size = wt.DWORD(0)
    iphlpapi.GetExtendedTcpTable(None, ctypes.byref(size), False, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0)
    if size.value <= 0:
        return []
    buf = (ctypes.c_ubyte * (size.value + 1024))()
    buf_size = wt.DWORD(len(buf))
    rc = iphlpapi.GetExtendedTcpTable(ctypes.byref(buf), ctypes.byref(buf_size), False, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0)
    if rc != 0:
        return []
    raw = bytes(buf[: buf_size.value])
    num_entries = struct.unpack_from("<I", raw, 0)[0]
    rows: list[dict[str, Any]] = []
    # MIB_TCPROW_OWNER_PID: 6 x DWORD (24 byte)
    for i in range(num_entries):
        off = 4 + i * 24
        if off + 24 > len(raw):
            break
        state, laddr, lport, raddr, rport, row_pid = struct.unpack_from("<6I", raw, off)
        if row_pid == pid:
            rows.append(
                {
                    "state": state,
                    "local": f"{socket.inet_ntoa(struct.pack('<I', laddr))}:{socket.ntohs(lport & 0xFFFF)}",
                    "remote": f"{socket.inet_ntoa(struct.pack('<I', raddr))}:{socket.ntohs(rport & 0xFFFF)}",
                }
            )
    return rows


class AurnsProcess:
    """Izole sandbox icinde canli Aurns.exe sureci ve Win32 kontrol sarmalayicisi."""

    def __init__(self, sandbox: SandboxEnv, extra_env: dict[str, str] | None = None, launch_timeout: float = 10.0) -> None:
        self.sandbox = sandbox
        self.extra_env = extra_env
        self.launch_timeout = launch_timeout
        self.proc: subprocess.Popen[bytes] | None = None
        self.main_hwnd: int | None = None

    @property
    def pid(self) -> int:
        assert self.proc is not None
        return self.proc.pid

    def start(self) -> "AurnsProcess":
        if not self.sandbox.exe_path.is_file():
            raise FileNotFoundError(f"Sandbox icinde Aurns.exe yok: {self.sandbox.exe_path}")
        env = self.sandbox.build_env(self.extra_env)
        self.proc = subprocess.Popen(
            [str(self.sandbox.exe_path)],
            cwd=str(self.sandbox.workdir),
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        _ACTIVE_PROCS.append(self.proc)
        self.main_hwnd = self.wait_main_window(timeout=self.launch_timeout)
        return self

    def is_running(self) -> bool:
        return self.proc is not None and self.proc.poll() is None

    def wait_main_window(self, timeout: float = 10.0) -> int:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if not self.is_running():
                raise RuntimeError(f"Aurns.exe pencere acmadan sonlandi (rc={self.proc.returncode if self.proc else None})")
            for w in list_windows_for_pid(self.pid):
                if w.visible and (w.class_name == "AurnsNativeClass" or "AURNS" in w.title.upper()):
                    return w.hwnd
            time.sleep(0.1)
        raise TimeoutError(f"Aurns.exe ana penceresi {timeout}s icinde gorunur olmadi")

    def list_windows(self) -> list[WindowInfo]:
        return list_windows_for_pid(self.pid)

    def find_child_edits(self) -> list[WindowInfo]:
        assert self.main_hwnd is not None
        return [c for c in list_child_windows(self.main_hwnd) if c.class_name.lower() == "edit"]

    def get_edit_hwnd(self, ctrl_id: int = 1010) -> int:
        edits = self.find_child_edits()
        for e in edits:
            if e.ctrl_id == ctrl_id:
                return e.hwnd
        raise LookupError(f"EDIT kontrolu bulunamadi (ctrl_id={ctrl_id}, mevcut={[e.ctrl_id for e in edits]})")

    def get_edit_text(self, ctrl_id: int = 1010) -> str:
        hwnd = self.get_edit_hwnd(ctrl_id)
        length = int(user32.SendMessageW(hwnd, WM_GETTEXTLENGTH, 0, 0))
        if length <= 0:
            return ""
        buf = ctypes.create_unicode_buffer(length + 2)
        got = int(user32.SendMessageW(hwnd, WM_GETTEXT, length + 2, ctypes.addressof(buf)))
        return buf.value[:got]

    def set_edit_text(self, text: str, ctrl_id: int = 1010, submit: bool = False) -> None:
        hwnd = self.get_edit_hwnd(ctrl_id)
        buf = ctypes.create_unicode_buffer(text)
        user32.SendMessageW(hwnd, WM_SETTEXT, 0, ctypes.addressof(buf))
        if submit:
            user32.PostMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 0)
            user32.PostMessageW(hwnd, WM_CHAR, VK_RETURN, 0)
            user32.PostMessageW(hwnd, WM_KEYUP, VK_RETURN, 0)

    def send_key(self, vk: int) -> None:
        assert self.main_hwnd is not None
        user32.PostMessageW(self.main_hwnd, WM_KEYDOWN, vk, 0)
        user32.PostMessageW(self.main_hwnd, WM_KEYUP, vk, 0)

    def click_client(self, x: int, y: int) -> None:
        assert self.main_hwnd is not None
        lp = ((y & 0xFFFF) << 16) | (x & 0xFFFF)
        user32.PostMessageW(self.main_hwnd, WM_LBUTTONDOWN, MK_LBUTTON, lp)
        user32.PostMessageW(self.main_hwnd, WM_LBUTTONUP, 0, lp)

    def capture_window_bgra(self) -> tuple[int, int, bytes]:
        assert self.main_hwnd is not None
        r = wt.RECT()
        user32.GetWindowRect(self.main_hwnd, ctypes.byref(r))
        w = max(1, r.right - r.left)
        h = max(1, r.bottom - r.top)
        hdc_screen = user32.GetDC(0)
        hdc_mem = gdi32.CreateCompatibleDC(hdc_screen)
        hbmp = gdi32.CreateCompatibleBitmap(hdc_screen, w, h)
        old = gdi32.SelectObject(hdc_mem, hbmp)
        try:
            ok = user32.PrintWindow(self.main_hwnd, hdc_mem, PW_RENDERFULLCONTENT)
            if not ok:
                user32.PrintWindow(self.main_hwnd, hdc_mem, 0)
            bmi = BITMAPINFO()
            bmi.bmiHeader.biSize = ctypes.sizeof(BITMAPINFOHEADER)
            bmi.bmiHeader.biWidth = w
            bmi.bmiHeader.biHeight = -h  # top-down
            bmi.bmiHeader.biPlanes = 1
            bmi.bmiHeader.biBitCount = 32
            bmi.bmiHeader.biCompression = 0  # BI_RGB
            raw = (ctypes.c_ubyte * (w * h * 4))()
            gdi32.GetDIBits(hdc_mem, hbmp, 0, h, ctypes.byref(raw), ctypes.byref(bmi), 0)
            return w, h, bytes(raw)
        finally:
            gdi32.SelectObject(hdc_mem, old)
            gdi32.DeleteObject(hbmp)
            gdi32.DeleteDC(hdc_mem)
            user32.ReleaseDC(0, hdc_screen)

    def has_forbidden_win32_popups(self) -> list[WindowInfo]:
        """#32770 (MessageBoxW/Dialog) ve #32768 (TrackPopupMenu) pencerelerini tarar."""
        bad: list[WindowInfo] = []
        for w in self.list_windows():
            if w.class_name in ("#32770", "#32768"):
                bad.append(w)
        return bad

    def measure_idle_stats(self, duration_s: float = 2.0) -> IdleStats:
        t0_cpu = get_process_cpu_times_100ns(self.pid)
        t0_wall = time.monotonic()
        time.sleep(duration_s)
        t1_cpu = get_process_cpu_times_100ns(self.pid)
        t1_wall = time.monotonic()
        elapsed_s = max(0.001, t1_wall - t0_wall)
        cpu_ms = max(0.0, (t1_cpu - t0_cpu) / 10_000.0)
        ncpu = max(1, int(kernel32.GetActiveProcessorCount(0xFFFF)))
        cpu_pct = (cpu_ms / (elapsed_s * 1000.0 * ncpu)) * 100.0
        ws, priv = get_process_memory(self.pid)
        tcps = list_tcp_connections_for_pid(self.pid)
        return IdleStats(
            duration_s=elapsed_s,
            cpu_ms=cpu_ms,
            cpu_pct=cpu_pct,
            working_set_bytes=ws,
            private_bytes=priv,
            tcp_connections=tcps,
        )

    def close_graceful(self, timeout: float = 5.0) -> int | None:
        if self.proc is None:
            return None
        if self.proc.poll() is None and self.main_hwnd is not None:
            user32.PostMessageW(self.main_hwnd, WM_CLOSE, 0, 0)
            try:
                return self.proc.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                pass
        if self.proc.poll() is None:
            self.proc.kill()
            try:
                return self.proc.wait(timeout=3.0)
            except subprocess.TimeoutExpired:
                return None
        return self.proc.returncode

    def __enter__(self) -> "AurnsProcess":
        return self.start()

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close_graceful()
        if self.proc in _ACTIVE_PROCS:
            _ACTIVE_PROCS.remove(self.proc)


def launch_aurns(sandbox: SandboxEnv, extra_env: dict[str, str] | None = None, launch_timeout: float = 10.0) -> AurnsProcess:
    return AurnsProcess(sandbox=sandbox, extra_env=extra_env, launch_timeout=launch_timeout)


def _rva_to_offset(rva: int, sections: list[tuple[int, int, int, int]]) -> int | None:
    for vaddr, vsize, raw_size, raw_ptr in sections:
        span = max(vsize, raw_size)
        if vaddr <= rva < vaddr + span:
            off = raw_ptr + (rva - vaddr)
            return off
    return None


def _read_cstr(data: bytes, offset: int) -> str:
    if offset < 0 or offset >= len(data):
        return ""
    end = data.find(b"\x00", offset)
    if end == -1:
        end = len(data)
    return data[offset:end].decode("ascii", errors="replace")


def read_pe_imports(exe_path: Path) -> dict[str, list[str]]:
    """Saf Python PE32/PE32+ import tablosu okuyucu."""
    data = exe_path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError(f"Gecerli MZ/PE basligi degil: {exe_path}")
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe_off : pe_off + 4] != b"PE\x00\x00":
        raise ValueError(f"PE imzasi bulunamadi: {exe_path}")
    num_sections = struct.unpack_from("<H", data, pe_off + 6)[0]
    opt_hdr_size = struct.unpack_from("<H", data, pe_off + 20)[0]
    opt_off = pe_off + 24
    magic = struct.unpack_from("<H", data, opt_off)[0]
    if magic == 0x20B:  # PE32+
        is_64 = True
        data_dir_off = opt_off + 112
    elif magic == 0x10B:  # PE32
        is_64 = False
        data_dir_off = opt_off + 96
    else:
        raise ValueError(f"Bilinmeyen PE magic: 0x{magic:x}")

    import_rva, import_size = struct.unpack_from("<II", data, data_dir_off + 8)
    sec_off = opt_off + opt_hdr_size
    sections: list[tuple[int, int, int, int]] = []
    for i in range(num_sections):
        s = sec_off + i * 40
        vsize, vaddr, raw_size, raw_ptr = struct.unpack_from("<4I", data, s + 8)
        sections.append((vaddr, vsize, raw_size, raw_ptr))

    if import_rva == 0 or import_size == 0:
        return {}
    imp_off = _rva_to_offset(import_rva, sections)
    if imp_off is None:
        return {}

    imports: dict[str, list[str]] = {}
    idx = 0
    while True:
        desc_off = imp_off + idx * 20
        if desc_off + 20 > len(data):
            break
        orig_first_thunk, _td, _fc, name_rva, first_thunk = struct.unpack_from("<5I", data, desc_off)
        if orig_first_thunk == 0 and name_rva == 0 and first_thunk == 0:
            break
        name_off = _rva_to_offset(name_rva, sections)
        dll_name = _read_cstr(data, name_off) if name_off is not None else ""
        thunk_rva = orig_first_thunk if orig_first_thunk != 0 else first_thunk
        thunk_off = _rva_to_offset(thunk_rva, sections)
        funcs: list[str] = []
        if thunk_off is not None:
            step = 8 if is_64 else 4
            fmt = "<Q" if is_64 else "<I"
            ord_flag = (1 << 63) if is_64 else (1 << 31)
            j = 0
            while thunk_off + j * step + step <= len(data):
                val = struct.unpack_from(fmt, data, thunk_off + j * step)[0]
                if val == 0:
                    break
                if val & ord_flag:
                    funcs.append(f"ORDINAL_{val & 0xFFFF}")
                else:
                    hint_off = _rva_to_offset(val & 0x7FFFFFFF, sections)
                    if hint_off is not None and hint_off + 2 < len(data):
                        funcs.append(_read_cstr(data, hint_off + 2))
                j += 1
        if dll_name:
            imports.setdefault(dll_name.lower(), []).extend(funcs)
        idx += 1
    return imports
