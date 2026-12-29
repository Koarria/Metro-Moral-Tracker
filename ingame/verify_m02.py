"""Read-only validation of both Windows builds, without loading the DLL."""
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parent
PINS = {
    "minhook": "c3fcafdc10146beb5919319d0683e44e3c30d537",
    "imgui": "f5befd2d29e66809cd1110a152e375a7f1981f06",
}

def require(condition, message):
    if not condition:
        raise ValueError(message)

def inspect_pe(data):
    def get(fmt, offset):
        return struct.unpack_from("<"+fmt, data, offset)[0]
    pe = get("I", 60)
    opt = pe + 24
    require(data[:2] == b"MZ" and data[pe:pe+4] == b"PE\0\0" and
            get("H", pe+4) == 0x8664 and get("H", opt) == 0x20b and
            get("H", pe+22) & 0x2000, "Expected x64 PE DLL")
    require(get("H", opt+70) & 0x4160 == 0x4160, "Missing CFG, ASLR, high entropy VA or NX")
    sections = []
    end = 0
    for i in range(get("H", pe+6)):
        pos = opt + get("H",pe+20) + 40*i
        rva, size, raw = struct.unpack_from("<III", data, pos+12)
        require(get("I",pos+36) & 0xa0000000 != 0xa0000000, "Writable executable section")
        require(raw+size <= len(data), "Truncated section")
        sections.append((rva,size,raw))
        end = max(end,raw+size)
    require(end == len(data), "Unexpected trailing data in unsigned candidate")
    def offset(rva, size):
        for start, available, raw in sections:
            if start <= rva and rva+size <= start+available:
                return raw+rva-start
        raise ValueError("Invalid directory or table")
    def directory(index, minimum):
        rva,size = struct.unpack_from("<II",data,opt+112+8*index)
        require(rva and size >= minimum,"Missing PE directory")
        return offset(rva,minimum)
    config = directory(10,148)
    require(get("I",config)>=148 and get("Q",config+88), "Missing security cookie")
    flags = get("I",config+144)
    require(flags & 0x500 == 0x500, "Missing CFG instrumentation or function table")
    count = get("Q",config+136)
    require(count>0, "Empty CFG function table")
    offset(get("Q",config+128)-get("Q",opt+24),count*(4+(flags>>28)))
    exports = directory(0,40)
    require(get("I",exports+20)==get("I",exports+24)==1,"Unexpected export count")
    name = offset(get("I",offset(get("I",exports+32),4)),19)
    require(data.startswith(b"DirectInput8Create\0",name),"Unexpected DLL export")
    print("Verified CFG targets:",count,"| NX, ASLR, high entropy, cookie, sections, export OK")

def main(lang):
    require(lang in ("DE","EN"),"Invalid language")
    first = ROOT / ("build" if lang=="DE" else "build-en")
    copies = []
    report = []
    for build in (first,ROOT/"repeat"):
        for name,pin in PINS.items():
            repo = build/"_deps"/(name+"-src")
            def git(*args):
                return subprocess.check_output(["git","-C",str(repo),*args],text=True).strip()
            require(git("rev-parse","HEAD")==pin and not git("status","--porcelain","--untracked-files=no"),name+" changed")
        data = (build/"Release/dinput8.dll").read_bytes()
        inspect_pe(data)
        copies.append(data)
        report.append(build.name+" DLL SHA256 "+hashlib.sha256(data).hexdigest())
    require(copies[0]==copies[1],"Independent build directories produced different DLLs")
    dist = ROOT/"dist"
    archive = dist/f"Metro_Moral_Tracker_Ingame_{lang}.zip"
    with zipfile.ZipFile(archive) as z:
        require(z.read("dinput8.dll")==copies[0] and z.testzip() is None,"Archive discrepancy")
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    require((dist/f"SHA256-INGAME-{lang}.txt").read_text().split()[0]==digest,"Archive hash mismatch")
    report += [f"{k} {v}" for k,v in PINS.items()]
    report += ["Identical DLL bytes in two clean build directories on one runner.",
               "Verified CFG instrumentation and table, cookie, ASLR, NX, sections, export and package."]
    (dist/f"SECURITY-{lang}.txt").write_text("\n".join(report)+"\n",encoding="ascii")
    print(*report,sep="\n")

if __name__=="__main__":
    main(sys.argv[1])
