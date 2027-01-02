"""Repackage the verified storefront-independent candidate as a two-file release ZIP.

All third-party license notices accompany the DLL as INI comments, so
the downloaded archive needs no extra files. Settings remain unchanged.
Run only after package_release.py and verify_m02.py succeed for the selected language.
"""
from pathlib import Path
import argparse
import hashlib
import zipfile
import xml.etree.ElementTree as ET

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


def verify_clean_build(build, language):
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    english = "ON" if language == "EN" else "OFF"
    for option in (f"METRO_HUD_ENGLISH:BOOL={english}",
                   "METRO_SAFE_HOOK_STARTUP:BOOL=ON",
                   "METRO_CRASH_DIAGNOSTIC:BOOL=OFF"):
        if option not in cache.splitlines():
            raise ValueError("Unexpected CMake configuration: " + option)
    ns = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
    project = ET.parse(build / "dinput8.vcxproj").getroot()
    sources = [item.get("Include", "") for item in project.findall(".//m:ClCompile", ns)]
    if any("diagnostic_win.cpp" in source.lower() for source in sources):
        raise ValueError("Diagnostic logger is compiled into dinput8")
    definitions = ";".join(n.text or "" for n in project.findall(".//m:PreprocessorDefinitions", ns))
    if ("METRO_CRASH_DIAGNOSTIC" in definitions
            or "METRO_SAFE_HOOK_STARTUP=1" not in definitions
            or ("METRO_HUD_ENGLISH=1" in definitions) != (language == "EN")):
        raise ValueError("Unexpected project definitions")
    if not any("input_forwarding_win.cpp" in source.lower() for source in sources):
        raise ValueError("Validated DirectInput forwarding source missing")
    dll = (build / "Release/dinput8.dll").read_bytes()
    markers = (
        "MetroMoralTracker-Diagnostic.txt",
        "Crash Diagnostic EN Test",
        "DirectInput export reached; DLL attach completed",
        "Safe startup: live reference and stable game window ready",
        "Safe DXGI activation: MH_ApplyQueued begin",
        "Safe DXGI status snapshot:",
        "DX11 legacy probe: D3D11CreateDeviceAndSwapChain begin",
        "DX11 flip: CreateSwapChainForHwnd begin",
        "DX12 probe: D3D12CreateDevice begin",
        "Tracker worker: stable data published (no values logged)",
        "First HUD frame: ImGui DX11 RenderDrawData returned",
        "Privacy: fixed checkpoint labels",
        "Hook %s: %s (MinHook status)",
        "MetroMoralTracker-M08.log",
        "System DirectInput module path verified (no path logged)",
        "DirectInput export owner and executable system-image memory verified",
        "DirectInput recursive entry detected; using alternate object creation",
        "DirectInput alternate reentry blocked (count)",
        "DirectInput resolution reentry blocked (count)",
        "DirectInput alternate: Initialize returned (HRESULT)",
        "DirectInput alternate: DllGetClassObject begin",
        "DirectInput8Create export missing",
        "DllGetClassObject export missing",
        "DirectInput requested interface: ANSI",
        "Outermost DirectInput call succeeded with a real object; runtime may start",
        "Original DirectInput8Create call: begin",
        "Safe startup: outermost DirectInput succeeded; waiting for live reference and stable game window",
        "MH_EnableHook begin",
        "DXGI initial factory method hooks: begin",
    )
    for marker in markers:
        if marker.encode("ascii") in dll or marker.encode("utf-16le") in dll:
            raise ValueError("Diagnostic marker found in compiled DLL: " + marker)
    print("Verified safe startup enabled, diagnostic source/definition absent and diagnostic markers absent:", build.name)


def main(language):
    first = ROOT / ("build-en" if language == "EN" else "build")
    for build in (first, ROOT / "repeat"):
        verify_clean_build(build, language)
    name = f"Metro_Moral_Tracker_Ingame_Universal_v1.1.5_{language}.zip"
    dll_path = ROOT / ("build-en" if language == "EN" else "build") / "Release/dinput8.dll"
    verify_dll(dll_path)
    verify_language(dll_path, language)
    dll = dll_path.read_bytes()
    for old_hash in (STEAM_HASH, EPIC_HASH):
        if (old_hash in dll.lower() or old_hash.decode("ascii").encode("utf-16le") in dll.lower()
                or bytes.fromhex(old_hash.decode("ascii")) in dll):
            raise ValueError("Old fixed executable hash found in release DLL")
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
            raise ValueError("Unexpected release archive entries")
        if z.testzip() is not None or z.read("dinput8.dll") != dll or z.read("MetroMoralTracker.ini") != packed_ini:
            raise ValueError("Release package verification failed")
    unpacked = DIST / f"universal-release-{language}"
    unpacked.mkdir(exist_ok=True)
    (unpacked / "MetroMoralTracker.ini").write_bytes(packed_ini)
    print("Verified absence of both old executable hashes, correct language catalog, exact tested DLL, INI settings and license notices.")
    print("INI size:", len(packed_ini), "bytes (production loader maximum 16384)")
    info = [
        f"{hashlib.sha256(dll).hexdigest()}  dinput8.dll",
        f"{hashlib.sha256(packed_ini).hexdigest()}  MetroMoralTracker.ini",
        f"{hashlib.sha256(target.read_bytes()).hexdigest()}  {name}",
    ]
    (DIST / f"SHA256-UNIVERSAL-RELEASE-{language}.txt").write_text("\n".join(info)+"\n", encoding="ascii")
    print(*info, sep="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--language", choices=("DE", "EN"), required=True)
    main(parser.parse_args().language)
