"""Package only the tested English DLL and INI, including all dependency notices.

The normal release packager remains untouched. This candidate is not a release.
"""
import hashlib
from pathlib import Path
import subprocess
import tempfile
import zipfile

from package_release import ROOT, OUT, verify_dll, verify_language
from verify_m02 import inspect_pe, require

BUILD = ROOT / "build-en"
ZIP_NAME = "Metro_Moral_Tracker_Ingame_EN_Minimal_Test.zip"
INI_NAME = "MetroMoralTracker.ini"
DLL_NAME = "dinput8.dll"
MAX_CONFIG_BYTES = 16384

LICENSES = {
    "Inter (SIL OFL 1.1)": ROOT / "licenses" / "Inter-OFL.txt",
    "Dear ImGui (MIT)": BUILD / "_deps" / "imgui-src" / "LICENSE.txt",
    "MinHook and Hacker Disassembler Engine (BSD notices)": BUILD / "_deps" / "minhook-src" / "LICENSE.txt",
}


def commented_notices():
    lines = ["", "; THIRD-PARTY NOTICES", "; These full notices are part of the distribution.",
             "; Preserve them when editing or redistributing this configuration."]
    for name, path in LICENSES.items():
        lines += [";", "; " + name, ";"]
        source = path.read_text(encoding="utf-8-sig")
        require(bool(source.strip()), f"Missing license: {name}")
        # Prefix every line, including empty lines, so no license wording is
        # ever interpreted as an INI setting. Retain the full original text.
        lines.extend("; " + line for line in source.splitlines())
    return "\n".join(lines) + "\n"


def make_ini():
    ini_path = BUILD / "Release" / INI_NAME
    original = ini_path.read_bytes()
    require(original == (ROOT / INI_NAME).read_bytes(), "Unexpected config template change")
    ini = original.decode("utf-8-sig").replace("\r\n", "\n").rstrip("\n") + "\n"
    ini += commented_notices()
    data = ini.encode("utf-8")
    # Leave space for reasonable user edits (e.g. longer valid hotkey values).
    require(len(data) <= MAX_CONFIG_BYTES - 1024, "Notices would exceed safe config size")
    for path in LICENSES.values():
        expected = "\n".join("; " + line for line in path.read_text(encoding="utf-8-sig").splitlines())
        require(expected in ini, f"Full license missing: {path.name}")
    return data


def main():
    dll_path = BUILD / "Release" / DLL_NAME
    verify_dll(dll_path)
    verify_language(dll_path, "EN")
    dll = dll_path.read_bytes()
    inspect_pe(dll)
    ini = make_ini()
    OUT.mkdir(exist_ok=True)
    target = OUT / ZIP_NAME
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr(DLL_NAME, dll)
        z.writestr(INI_NAME, ini)
    with zipfile.ZipFile(target) as z:
        require(sorted(z.namelist()) == sorted([DLL_NAME, INI_NAME]), "Unexpected ZIP contents")
        require(z.testzip() is None, "ZIP CRC mismatch")
        require(z.read(DLL_NAME) == dll and z.read(INI_NAME) == ini, "ZIP content mismatch")
        # Run the real parser against the exact bytes that are shipped.
        with tempfile.TemporaryDirectory() as tmp:
            packaged = Path(tmp) / INI_NAME
            packaged.write_bytes(z.read(INI_NAME))
            subprocess.run([str(BUILD / "Release" / "minimal_ini_tests.exe"), str(packaged)], check=True)
    hashes = [
        f"{hashlib.sha256(target.read_bytes()).hexdigest()}  {ZIP_NAME}",
        f"{hashlib.sha256(dll).hexdigest()}  {DLL_NAME}",
        f"{hashlib.sha256(ini).hexdigest()}  {INI_NAME}",
    ]
    report = ["Verified English minimal test ZIP: exactly dinput8.dll and MetroMoralTracker.ini.",
              f"INI size: {len(ini)} bytes (< {MAX_CONFIG_BYTES + 1}); full dependency notices included.",
              "The production INI parser accepted both default and customized settings.",
              "English catalog, PE security flags and ZIP content verified.",
              *hashes]
    (OUT / "MINIMAL-EN-VERIFICATION.txt").write_text("\n".join(report) + "\n", encoding="utf-8")
    (OUT / "SHA256-MINIMAL-EN.txt").write_text("\n".join(hashes) + "\n", encoding="ascii")
    print(*report, sep="\n")


if __name__ == "__main__":
    main()
