"""Read-only process discovery and Windows x64 PE inspection."""
from __future__ import annotations
import csv
import ctypes as C
from ctypes import wintypes as W
import os
from pathlib import Path
import struct
import subprocess

EXPECTED_SHA = '8b16746b2786ea3de533c8aec6fddb96de72633ef0b4234f6eb0eed1509adb31'


def pids():
    # The windowed standalone build must not flash a console while polling.
    tasklist = Path(os.environ.get('SystemRoot', r'C:\Windows')) / 'System32' / 'tasklist.exe'
    try:
        raw = subprocess.check_output([str(tasklist), '/FI', 'IMAGENAME eq metro.exe', '/FO', 'CSV', '/NH'],
                                      text=True, errors='replace', timeout=10,
                                      stdin=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                      creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as exc:
        raise RuntimeError('Windows-Prozessliste momentan nicht lesbar.') from exc
    return [int(row[1]) for row in csv.reader(raw.splitlines())
            if len(row) >= 2 and row[0].lower() == 'metro.exe' and row[1].isdigit()]


def main_module(memory):
    psapi = C.WinDLL('psapi', use_last_error=True)
    enum = psapi.EnumProcessModulesEx
    enum.argtypes = [W.HANDLE, C.POINTER(W.HMODULE), W.DWORD, C.POINTER(W.DWORD), W.DWORD]
    enum.restype = W.BOOL
    modules = (W.HMODULE * 1024)()
    needed = W.DWORD()
    if not enum(memory.handle, modules, C.sizeof(modules), C.byref(needed), 3):
        raise C.WinError(C.get_last_error())
    if needed.value < C.sizeof(W.HMODULE) or needed.value > C.sizeof(modules):
        raise RuntimeError('Modulliste unvollstaendig.')
    get_name = psapi.GetModuleFileNameExW
    get_name.argtypes = [W.HANDLE, W.HMODULE, W.LPWSTR, W.DWORD]
    get_name.restype = W.DWORD
    buf = C.create_unicode_buffer(32768)
    if not get_name(memory.handle, modules[0], buf, len(buf)):
        raise C.WinError(C.get_last_error())
    if Path(buf.value).name.lower() != 'metro.exe':
        raise RuntimeError('Hauptmodul ist nicht metro.exe.')
    return int(modules[0])


def parse_pe(path):
    raw = path.read_bytes()
    if raw[:2] != b'MZ':
        raise ValueError('Keine PE-Datei.')
    pe = struct.unpack_from('<I', raw, 0x3c)[0]
    if raw[pe:pe+4] != b'PE\x00\x00' or struct.unpack_from('<H', raw, pe+4)[0] != 0x8664:
        raise ValueError('Keine x64-PE-Datei.')
    n = struct.unpack_from('<H', raw, pe+6)[0]
    opt = struct.unpack_from('<H', raw, pe+20)[0]
    if struct.unpack_from('<H', raw, pe+24)[0] != 0x20b:
        raise ValueError('Keine PE32+-Datei.')
    table = pe+24+opt
    sections = {}
    for i in range(n):
        name, vs, va, rs, ro = struct.unpack_from('<8s4I', raw, table+40*i)
        sections[name.rstrip(b'\x00').decode('ascii')] = (vs, va, rs, ro)
    tsize, trva, _, _ = sections['.text']
    if not 0 < tsize <= 32*1024*1024:
        raise ValueError('Unerwartete .text-Groesse.')
    # The PE exception table supplies approximate function extents on x64.
    ps, _, prs, pro = sections['.pdata']
    functions = []
    for pos in range(pro, pro+min(ps, prs)-11, 12):
        start, end, _ = struct.unpack_from('<III', raw, pos)
        if trva <= start < end <= trva+tsize:
            functions.append((start, end))
    return trva, tsize, sorted(set(functions))
