"""Repackage the verified English Epic candidate as a two-file test ZIP.

All third-party license notices accompany the DLL as INI comments, so
the downloaded archive needs no extra files. Settings remain unchanged.
Run only after package_release.py EN and verify_m02.py EN succeed.
"""
from pathlib import Path
import hashlib
import zipfile

from package_release import verify_dll, verify_language

ROOT = Path(__file__).resolve().parent
DIST = ROOT / "dist"
NAME = "Metro_Moral_Tracker_Ingame_Epic_EN_Test1.zip"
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


def main():
    dll_path = ROOT / "build-en/Release/dinput8.dll"
    verify_dll(dll_path)
    verify_language(dll_path, "EN")
    dll = dll_path.read_bytes()
    if EPIC_HASH not in dll or STEAM_HASH in dll:
        raise ValueError("DLL does not contain the intended Epic-only identity")
    baseline = DIST / "Metro_Moral_Tracker_Ingame_EN.zip"
    checksum = (DIST / "SHA256-INGAME-EN.txt").read_text().split()[0]
    if hashlib.sha256(baseline.read_bytes()).hexdigest() != checksum:
        raise ValueError("Verified source English ZIP has changed")
    with zipfile.ZipFile(baseline) as z:
        if z.read("dinput8.dll") != dll or z.testzip() is not None:
            raise ValueError("English source ZIP does not match the tested DLL")
        ini = z.read("MetroMoralTracker.ini")
        if ini != (ROOT / "MetroMoralTracker.ini").read_bytes():
            raise ValueError("Source INI has changed")
        packed_ini = with_notices(ini, [(p, z.read(p)) for p in LICENSE_PATHS])
    target = DIST / NAME
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr("dinput8.dll", dll)
        z.writestr("MetroMoralTracker.ini", packed_ini)
    with zipfile.ZipFile(target) as z:
        if sorted(z.namelist()) != ["MetroMoralTracker.ini", "dinput8.dll"]:
            raise ValueError("Unexpected test archive entries")
        if z.testzip() is not None or z.read("dinput8.dll") != dll or z.read("MetroMoralTracker.ini") != packed_ini:
            raise ValueError("Epic package verification failed")
    unpacked = DIST / "epic-test"
    unpacked.mkdir(exist_ok=True)
    (unpacked / "MetroMoralTracker.ini").write_bytes(packed_ini)
    print("Verified Epic-only hash, English catalog, exact tested DLL, INI settings and accompanying license notices.")
    print("INI size:", len(packed_ini), "bytes (production loader maximum 16384)")
    info = [
        f"{hashlib.sha256(dll).hexdigest()}  dinput8.dll",
        f"{hashlib.sha256(packed_ini).hexdigest()}  MetroMoralTracker.ini",
        f"{hashlib.sha256(target.read_bytes()).hexdigest()}  {NAME}",
    ]
    (DIST / "SHA256-EPIC-TEST.txt").write_text("\n".join(info)+"\n", encoding="ascii")
    print(*info, sep="\n")


if __name__ == "__main__":
    main()
