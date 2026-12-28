"""Pack the already-tested Windows x64 DLL, configuration and notices."""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import zipfile

ROOT = Path(__file__).resolve().parent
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


def verify_language(path, language):
    # Every rendered hint and chapter note must be present in the compiled DLL.
    # This catches a German binary packaged as English (or vice versa).
    data = path.read_bytes()
    target = ROOT / ("moral_hints.en.json" if language == "EN" else "moral_hints.json")
    other = ROOT / ("moral_hints.json" if language == "EN" else "moral_hints.en.json")
    def texts(file):
        doc = json.loads(file.read_text(encoding="utf-8"))
        return [e["hint"] for e in doc["events"]] + list(doc["chapter_notes"].values())
    expected = set(texts(target))
    foreign = set(texts(other)) - expected
    assert len(expected) == 155
    missing = [hint for hint in expected if hint.encode("utf-8") + b"\0" not in data]
    wrong = [hint for hint in foreign if hint.encode("utf-8") + b"\0" in data]
    if missing or wrong:
        raise ValueError(f"{language} catalog mismatch: {len(missing)} missing, {len(wrong)} foreign strings")
    print(f"Verified {language} DLL: all 150 event hints and five chapter notes, no foreign catalog strings.")


def pack(language="DE"):
    build = ROOT / ("build-en" if language == "EN" else "build")
    binary = build / "Release"
    archive_name = f"Metro_Moral_Tracker_Ingame_{language}.zip"
    dll = binary / "dinput8.dll"
    verify_dll(dll)
    verify_language(dll, language)
    files = {
        "dinput8.dll": dll,
        "MetroMoralTracker.ini": binary / "MetroMoralTracker.ini",
        "README.md": ROOT / ("README.en.md" if language == "EN" else "README.md"),
        "licenses/Inter-OFL.txt": ROOT / "licenses" / "Inter-OFL.txt",
        "licenses/Dear-ImGui-LICENSE.txt": build / "_deps" / "imgui-src" / "LICENSE.txt",
        "licenses/MinHook-LICENSE.txt": build / "_deps" / "minhook-src" / "LICENSE.txt",
    }
    assert files["MetroMoralTracker.ini"].read_bytes() == (ROOT / "MetroMoralTracker.ini").read_bytes()
    assert all(p.is_file() and p.stat().st_size for p in files.values())
    OUT.mkdir(exist_ok=True)
    target = OUT / archive_name
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, path in files.items():
            z.write(path, name)
    with zipfile.ZipFile(target) as z:
        assert set(z.namelist()) == set(files)
        assert z.testzip() is None
        for name, path in files.items():
            assert z.read(name) == path.read_bytes()
    (OUT / f"SHA256-INGAME-{language}.txt").write_text(hashlib.sha256(target.read_bytes()).hexdigest() + "  " + archive_name + "\n", encoding="ascii")
    print(f"Packaged {target}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--language", choices=("DE", "EN"), default="DE")
    pack(parser.parse_args().language)
