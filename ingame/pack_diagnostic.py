"""Verify a DE diagnostic build and prepare the isolated artifact directory."""
from pathlib import Path
from package_release import verify_dll, verify_language
import hashlib
import shutil

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build-diag"
BIN = BUILD / "Release"
OUT = ROOT / "dist-diagnostic"

dll = BIN / "dinput8.dll"
verify_dll(dll)
verify_language(dll, "DE")
data = dll.read_bytes()
assert "MetroMoralTracker-Diagnostic.log".encode("utf-16le") in data
assert b"Metro Moral Tracker 1.4.1 DE diagnostic" in data

# Integration tests must actually have generated a useful log, not just built a DLL.
log = (BIN / "MetroMoralTracker-Diagnostic.log").read_text(encoding="ascii")
for marker in (
    "Metro Moral Tracker 1.4.1 DE diagnostic", "buffer=1280x720",
    "buffer=2560x1440", "Backend ready", "DRAW", "HIDDEN",
    "DXGI_PRESENT_TEST", "renderer exception", "retry cooldown", "HEARTBEAT",
):
    assert marker in log, f"Missing diagnostic marker: {marker}"
assert log.count("QA_LIMIT     repeat") == 1, log
assert log.count("QA_LIMIT     changed") == 1, log
print("Verified diagnostic log: 720p -> 1440p, hidden HUD, retry, heartbeat and rate limiting.")
if OUT.exists():
    shutil.rmtree(OUT)
OUT.mkdir()
files = {
    "dinput8.dll": dll,
    "README-Diagnose.txt": ROOT / "README-Diagnose.txt",
    "licenses/Inter-OFL.txt": ROOT / "licenses" / "Inter-OFL.txt",
    "licenses/Dear-ImGui-LICENSE.txt": BUILD / "_deps" / "imgui-src" / "LICENSE.txt",
    "licenses/MinHook-LICENSE.txt": BUILD / "_deps" / "minhook-src" / "LICENSE.txt",
}
for name, src in files.items():
    dest = OUT / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dest)
    assert src.read_bytes() == dest.read_bytes()
(OUT / "SHA256.txt").write_text(hashlib.sha256(data).hexdigest() + "  dinput8.dll\n", encoding="ascii")
print("Packaged German diagnostic DLL, instructions, checksums and license notices; existing INI is preserved.")
