"""Repackage the verified English crash diagnostic candidate as a two-file test ZIP.

All third-party license notices accompany the DLL as INI comments, so
the downloaded archive needs no extra files. Settings remain unchanged.
Run only after package_release.py and verify_m02.py succeed for the selected language.
"""
from pathlib import Path
import argparse
import hashlib
import zipfile

from package_release import verify_dll, verify_language

ROOT = Path(__file__).resolve().parent
DIST = ROOT / "dist"
EPIC_HASH = b"506e96bef28d0f8f64e682ae0a7d64d8c7164e367154fc5ad4c8cc02871b8cf7"
STEAM_HASH = b"8b16746b2786ea3de533c8aec6fddb96de72633ef0b4234f6eb0eed1509adb31"
LICENSE_PATHS = (
    "licenses/Inter-OFL.txt",
    "licenses/Dear-ImGui-LICENSE.txt",
    "licenses/MinHook-LICENSE.txt",
)


def with_notices(original, notices):
    if not original.endswith(b"\n"):
        raise ValueError("Unexpected INI newline structure")
    # Keep the original file byte-for-byte, with notices appended as comments.
    comments = ["", "; THIRD-PARTY LICENSE NOTICES (not settings)"]
    for name, content in notices:
        text = content.decode("utf-8-sig")
        if not text.strip():
            raise ValueError("Empty license: " + name)
        comments += [";", "; " + name]
        comments += ["; " + line for line in text.splitlines()]
    result = original + ("\n".join(comments) + "\n").encode("utf-8")
    if len(result) >= 16385:
        raise ValueError("Packaged INI exceeds the production loader's size limit")
    if not all(not line.strip() or line.lstrip().startswith(b";")
               for line in result[len(original):].splitlines()):
        raise ValueError("Notice is not an INI comment")
    return result


def main(language):
    if language != "EN":
        raise ValueError("Crash diagnostic must be English")
    name = f"Metro_Moral_Tracker_Ingame_Crash_Diagnostic_{language}_Test3.zip"
    dll_path = ROOT / ("build-en" if language == "EN" else "build") / "Release/dinput8.dll"
    verify_dll(dll_path)
    verify_language(dll_path, language)
    dll = dll_path.read_bytes()
    if (b"Metro Moral Tracker Ingame 1.1.4 Crash Diagnostic EN Test 3" not in dll
            or "MetroMoralTracker-Diagnostic.txt".encode("utf-16le") not in dll
            or b"DirectInput recursive entry detected; using alternate object creation" not in dll
            or b"DirectInput alternate: Initialize returned (HRESULT)" not in dll
            or b"System DirectInput module path verified (no path logged)" not in dll
            or b"DirectInput export owner and executable system-image memory verified" not in dll
            or b"Outermost DirectInput call succeeded with a real object; runtime may start" not in dll
            or b"Safe startup: live reference and stable game window ready" not in dll
            or b"Safe DXGI activation: MH_ApplyQueued begin" not in dll
            or b"Safe DXGI startup: global factory and swap-chain-creation hooks disabled; Present methods only" not in dll
            or b"Safe DXGI status snapshot:" not in dll
            or b"DX11 legacy probe: D3D11CreateDeviceAndSwapChain begin" not in dll
            or b"Tracker worker: stable data published (no values logged)" not in dll
            or b"First HUD frame: ImGui DX11 RenderDrawData returned" not in dll):
        raise ValueError("Diagnostic logger or required checkpoint markers missing")
    for forbidden in (b"DXGI initial factory method hooks: begin", b"CreateDXGIFactory hook: original call begin",
                      b"CreateSwapChain hook: original call begin", b"MH_EnableHook begin"):
        if forbidden in dll:
            raise ValueError("Unexpected legacy immediate/factory hook checkpoint: " + repr(forbidden))
    for old_hash in (STEAM_HASH, EPIC_HASH):
        if (old_hash in dll.lower() or old_hash.decode("ascii").encode("utf-16le") in dll.lower()
                or bytes.fromhex(old_hash.decode("ascii")) in dll):
            raise ValueError("Old fixed executable hash found in test DLL")
    baseline = DIST / f"Metro_Moral_Tracker_Ingame_{language}.zip"
    checksum = (DIST / f"SHA256-INGAME-{language}.txt").read_text().split()[0]
    if hashlib.sha256(baseline.read_bytes()).hexdigest() != checksum:
        raise ValueError("Verified source ZIP has changed")
    with zipfile.ZipFile(baseline) as z:
        if z.read("dinput8.dll") != dll or z.testzip() is not None:
            raise ValueError("Source ZIP does not match the tested DLL")
        ini = z.read("MetroMoralTracker.ini")
        if ini != (ROOT / "MetroMoralTracker.ini").read_bytes():
            raise ValueError("Source INI has changed")
        packed_ini = with_notices(ini, [(p, z.read(p)) for p in LICENSE_PATHS])
    target = DIST / name
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr("dinput8.dll", dll)
        z.writestr("MetroMoralTracker.ini", packed_ini)
    with zipfile.ZipFile(target) as z:
        if sorted(z.namelist()) != ["MetroMoralTracker.ini", "dinput8.dll"]:
            raise ValueError("Unexpected test archive entries")
        if z.testzip() is not None or z.read("dinput8.dll") != dll or z.read("MetroMoralTracker.ini") != packed_ini:
            raise ValueError("Test package verification failed")
    unpacked = DIST / f"crash-diagnostic-{language}"
    unpacked.mkdir(exist_ok=True)
    (unpacked / "MetroMoralTracker.ini").write_bytes(packed_ini)
    print("Verified diagnostic checkpoint markers, absence of both old executable hashes, correct language catalog, exact tested DLL, INI settings and license notices.")
    print("INI size:", len(packed_ini), "bytes (production loader maximum 16384)")
    info = [
        f"{hashlib.sha256(dll).hexdigest()}  dinput8.dll",
        f"{hashlib.sha256(packed_ini).hexdigest()}  MetroMoralTracker.ini",
        f"{hashlib.sha256(target.read_bytes()).hexdigest()}  {name}",
    ]
    (DIST / f"SHA256-CRASH-DIAGNOSTIC-{language}.txt").write_text("\n".join(info)+"\n", encoding="ascii")
    print(*info, sep="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--language", choices=("DE", "EN"), required=True)
    main(parser.parse_args().language)
