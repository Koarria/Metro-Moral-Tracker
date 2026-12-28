"""Read-only process access for metro.exe."""
from __future__ import annotations
import ctypes as C
from ctypes import wintypes as W
import struct
import sys
from pathlib import Path
import hashlib

READ_ACCESS = 0x0410


class WinMemory:
    def __init__(self, pid: int):
        if sys.platform != "win32" or struct.calcsize("P") != 8:
            raise RuntimeError("64-Bit-Windows und 64-Bit-Python erforderlich.")
        self.k = C.WinDLL("kernel32", use_last_error=True)
        self.k.OpenProcess.argtypes = [W.DWORD, W.BOOL, W.DWORD]
        self.k.OpenProcess.restype = W.HANDLE
        self.k.CloseHandle.argtypes = [W.HANDLE]
        self.k.CloseHandle.restype = W.BOOL
        self.k.QueryFullProcessImageNameW.argtypes = [
            W.HANDLE, W.DWORD, W.LPWSTR, C.POINTER(W.DWORD)]
        self.k.QueryFullProcessImageNameW.restype = W.BOOL
        self.k.GetExitCodeProcess.argtypes = [W.HANDLE, C.POINTER(W.DWORD)]
        self.k.GetExitCodeProcess.restype = W.BOOL
        self.k.ReadProcessMemory.argtypes = [
            W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t,
            C.POINTER(C.c_size_t)]
        self.k.ReadProcessMemory.restype = W.BOOL
        self.handle = self.k.OpenProcess(READ_ACCESS, False, pid)
        if not self.handle:
            raise C.WinError(C.get_last_error())
        self.pid = pid
        try:
            buf = C.create_unicode_buffer(32768)
            length = W.DWORD(len(buf))
            if not self.k.QueryFullProcessImageNameW(
                    self.handle, 0, buf, C.byref(length)):
                raise C.WinError(C.get_last_error())
            self.path = Path(buf.value)
            if self.path.name.lower() != "metro.exe":
                raise RuntimeError("Abbruch: Der Prozess ist nicht metro.exe.")
        except BaseException:
            self.close()
            raise

    def close(self):
        if self.handle:
            self.k.CloseHandle(self.handle)
            self.handle = None

    def ensure_alive(self):
        code = W.DWORD()
        if not self.k.GetExitCodeProcess(self.handle, C.byref(code)):
            raise C.WinError(C.get_last_error())
        if code.value != 259:
            raise RuntimeError("Das Spiel wurde beendet. Messreihe nicht fortsetzen.")

    def read(self, address: int, n: int):
        buf = C.create_string_buffer(n)
        received = C.c_size_t()
        ok = self.k.ReadProcessMemory(
            self.handle, address, buf, n, C.byref(received))
        if not ok or received.value != n:
            return None
        return buf.raw


def sha256_file(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()
