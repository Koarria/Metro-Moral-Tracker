"""Verify and package the standalone Windows GUI diagnostic."""
from pathlib import Path
import hashlib
import struct
import zipfile

ROOT = Path(__file__).resolve().parent
BIN = ROOT / "build" / "Release" / "MetroLL_Compatibility_Diagnostic.exe"
OUT = ROOT / "dist"
NAME = "MetroLL_Compatibility_Diagnostic_v1.1.0.zip"


def check(ok, why):
    if not ok:
        raise ValueError(why)


def main():
    data = BIN.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    opt = pe + 24
    check(data[:2] == b"MZ" and data[pe:pe+4] == b"PE\0\0", "Invalid PE")
    check(struct.unpack_from("<H", data, pe+4)[0] == 0x8664, "Not x64")
    check(struct.unpack_from("<H", data, opt)[0] == 0x20b, "Not PE32+")
    check(not (struct.unpack_from("<H", data, pe+22)[0] & 0x2000), "Expected executable, not DLL")
    check(struct.unpack_from("<H", data, opt+68)[0] == 2, "Expected Windows GUI subsystem")
    check(struct.unpack_from("<H", data, opt+70)[0] & 0x4160 == 0x4160, "Missing CFG, ASLR or NX")
    for marker in (b"GetSaveFileNameW\0", b"BCryptHashData\0", b"CreateFileW\0",
                   b"ReadProcessMemory\0", b"OpenProcess\0", b"VirtualQueryEx\0",
                   b"CreateToolhelp32Snapshot\0", b"QueryFullProcessImageNameW\0"):
        check(marker in data, f"Expected API missing: {marker!r}")
    for marker in (b"WriteProcessMemory\0", b"CreateRemoteThread\0", b"CreateRemoteThreadEx\0",
                   b"VirtualAllocEx\0", b"VirtualProtectEx\0", b"AdjustTokenPrivileges\0",
                   b"WinHttpOpen\0", b"InternetOpenW\0", b"WSAStartup\0"):
        check(marker not in data, f"Unexpected API marker: {marker!r}")
    OUT.mkdir(exist_ok=True)
    target = OUT / NAME
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr(BIN.name, data)
        z.write(ROOT / "README.txt", "README.txt")
    with zipfile.ZipFile(target) as z:
        check(sorted(z.namelist()) == sorted([BIN.name,"README.txt"]), "Unexpected ZIP entries")
        check(z.read(BIN.name)==data and z.read("README.txt")== (ROOT / "README.txt").read_bytes()
              and z.testzip() is None, "ZIP verification failed")
    report = [
        "Verified Windows x64 GUI executable; CFG, ASLR, high entropy and NX present.",
        "Checked expected query/read-only process and file APIs; no listed memory-write, remote-execution, privilege elevation or network API markers.",
        "Verified ZIP contains only diagnostic executable and short English guide.",
        f"{hashlib.sha256(data).hexdigest()}  {BIN.name}",
        f"{hashlib.sha256(target.read_bytes()).hexdigest()}  {NAME}",
    ]
    (OUT / "SHA256-AND-VERIFICATION.txt").write_text("\n".join(report)+"\n", encoding="ascii")
    print(*report,sep="\n")


if __name__ == "__main__":
    main()
