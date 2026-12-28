"""Pack the already-tested Windows x64 DLL, configuration and notices."""
from pathlib import Path
import hashlib
import struct
import zipfile

ROOT = Path(__file__).resolve().parent
NAME = "Metro_Moral_Tracker_Ingame.zip"
BUILD = ROOT / "build"
BIN = BUILD / "Release"
OUT = ROOT / "dist"


def verify_dll(path):
    data = path.read_bytes()
    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError("Invalid DOS header")
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    if pe + 26 > len(data) or data[pe:pe+4] != b"PE\0\0":
        raise ValueError("Invalid PE header")
    if struct.unpack_from("<H", data, pe+4)[0] != 0x8664:
        raise ValueError("Not Windows x64")
    if not struct.unpack_from("<H", data, pe+22)[0] & 0x2000:
        raise ValueError("Not a DLL")
    if struct.unpack_from("<H", data, pe+24)[0] != 0x20b:
        raise ValueError("Not PE32+")
    # Guard against accidentally packaging an old diagnostic build.
    if b"MetroMoralTracker-M08.log" in data or "MetroMoralTracker-M08.log".encode("utf-16le") in data:
        raise ValueError("Old diagnostic logger found in binary")


def pack():
    dll = BIN / "dinput8.dll"
    verify_dll(dll)
    files = {
        "dinput8.dll": dll,
        "MetroMoralTracker.ini": BIN / "MetroMoralTracker.ini",
        "README.md": ROOT / "README.md",
        "licenses/Inter-OFL.txt": ROOT / "licenses" / "Inter-OFL.txt",
        "licenses/Dear-ImGui-LICENSE.txt": BUILD / "_deps" / "imgui-src" / "LICENSE.txt",
        "licenses/MinHook-LICENSE.txt": BUILD / "_deps" / "minhook-src" / "LICENSE.txt",
    }
    assert files["MetroMoralTracker.ini"].read_bytes() == (ROOT / "MetroMoralTracker.ini").read_bytes()
    assert all(p.is_file() and p.stat().st_size for p in files.values())
    OUT.mkdir(exist_ok=True)
    target = OUT / NAME
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, path in files.items():
            z.write(path, name)
    with zipfile.ZipFile(target) as z:
        assert set(z.namelist()) == set(files)
        assert z.testzip() is None
        for name, path in files.items():
            assert z.read(name) == path.read_bytes()
    (OUT / "SHA256-INGAME.txt").write_text(hashlib.sha256(target.read_bytes()).hexdigest() + "  " + NAME + "\n", encoding="ascii")
    print(f"Packaged {target}")


if __name__ == "__main__":
    pack()
