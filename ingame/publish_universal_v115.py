"""Publish both verified raw ZIPs in a new 1.1.5 release only."""
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import zipfile

REPO = "Koarria/Metro-Moral-Tracker"
TAG = "ingame-v1.1.5"
BASE = "91b4d9b155f826e808b9576d89b0f676eb7b93ba"
LANGUAGES = ("DE", "EN")
NAMES = {lang: f"Metro_Moral_Tracker_Ingame_Universal_v1.1.5_{lang}.zip" for lang in LANGUAGES}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def gh(*args):
    return subprocess.check_output(["gh", *args])


def get(path):
    return json.loads(gh("api", "repos/" + REPO + "/" + path))


def missing(path):
    result = subprocess.run(["gh", "api", "repos/" + REPO + "/" + path],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    require(result.returncode != 0 and b"HTTP 404" in result.stderr,
            "Target already exists or could not be verified absent: " + path)


def main():
    require(os.environ["GITHUB_REPOSITORY"] == REPO, "Unexpected repo")
    commit = os.environ["GITHUB_SHA"]
    run = int(os.environ["GITHUB_RUN_ID"])
    missing(f"releases/tags/{TAG}")
    missing(f"git/ref/tags/{TAG}")
    artifacts = get(f"actions/runs/{run}/artifacts?per_page=100")["artifacts"]
    digests, sizes, dlls, inis = {}, {}, {}, {}
    for lang in LANGUAGES:
        name = NAMES[lang]
        matches = [a for a in artifacts if a["name"] == name]
        require(len(matches) == 1, "Missing or ambiguous verified artifact: " + name)
        artifact = matches[0]["id"]
        meta = get(f"actions/artifacts/{artifact}")
        raw_digest = meta["digest"]
        digest = raw_digest.removeprefix("sha256:").lower()
        require(len(digest) == 64 and all(c in "0123456789abcdef" for c in digest), "Invalid artifact digest")
        require(meta["name"] == name and raw_digest == "sha256:" + digest
                and not meta["expired"] and meta["workflow_run"]["id"] == run
                and meta["workflow_run"]["head_sha"] == commit, "Artifact provenance mismatch")
        data = gh("api", f"repos/{REPO}/actions/artifacts/{artifact}/zip")
        if hashlib.sha256(data).hexdigest() != digest:
            with zipfile.ZipFile(io.BytesIO(data)) as wrapper:
                require(wrapper.namelist() == [name], "Unexpected artifact wrapper")
                data = wrapper.read(name)
        require(hashlib.sha256(data).hexdigest() == digest and len(data) == meta["size_in_bytes"], "Artifact bytes changed")
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            require(sorted(z.namelist()) == ["MetroMoralTracker.ini", "dinput8.dll"] and z.testzip() is None,
                    "Unexpected package content")
            dlls[lang] = hashlib.sha256(z.read("dinput8.dll")).hexdigest()
            inis[lang] = z.read("MetroMoralTracker.ini")
        Path(name).write_bytes(data)
        digests[lang] = digest
        sizes[lang] = len(data)
    require(inis["DE"] == inis["EN"], "Language INI discrepancy")
    require(dlls["DE"] != dlls["EN"], "Both languages unexpectedly have identical DLLs")
    note = f"""# Metro Moral Tracker Ingame v1.1.5 — Deutsch / English

Choose **one** ZIP: **DE** for German or **EN** for English. Both contain only `dinput8.dll` and `MetroMoralTracker.ini`.

## Deutsch

- Verbesserte DirectInput-Weiterleitung und Rekursionsschutz aus [Crash Diagnostic Test 3](https://github.com/{REPO}/releases/tag/ingame-crash-diagnostic-en-v1.1.4-test3).
- Verzögerte Initialisierung und gemeinsame Aktivierung der Present-Hooks; alle drei Grafikerkennungspfade bleiben erhalten.
- Keine feste EXE-Hash-, Storefront-, PE-Header- oder Versionsprüfung. Der Name metro.exe und bestehende Schutzprüfungen der laufenden Speicherstrukturen bleiben erhalten.
- Kein Diagnosecode in der veröffentlichten DLL, keine zusätzliche Diagnose-TXT.
- Unveränderte HUD-Funktionen, Moralkatalog, Tasten und Einstellungen.

Die zugrunde liegende Diagnoseversion wurde erfolgreich auf **Steam und Epic** getestet. Der Epic-Nutzer meldete zudem Erfolg mit seinen drei anderen Mods. GOG ist noch ungetestet. Beide diagnosefreien Release-DLLs haben die separaten automatisierten Tests bestanden; ein praktischer Spieltest genau dieser neuen DLLs steht noch aus.

Installation: Spiel schließen, die ZIP deiner Sprache entpacken und die bisherige eigene Tracker-DLL neben metro.exe ersetzen. Eine bereits konfigurierte INI behalten, andernfalls die mitgelieferte verwenden. Keine fremde dinput8.dll überschreiben.

## English

- Improved DirectInput forwarding and recursion handling from [Crash Diagnostic Test 3](https://github.com/{REPO}/releases/tag/ingame-crash-diagnostic-en-v1.1.4-test3).
- Delayed startup and batched Present hooks; retains all three graphics discovery paths.
- No fixed game EXE hash, storefront, on-disk PE header or version check. The metro.exe basename guard and existing live-code and memory-layout checks remain.
- No diagnostic logger, diagnostic counters or diagnostic TXT creation in these binaries.
- Existing HUD features, moral catalog, hotkeys and configuration remain unchanged.

The underlying diagnostic build was successfully tested on **Steam and Epic**, and the Epic tester reported success with their three other mods. GOG is not verified. Both logging-free release DLLs passed separate automated tests; these exact newly built DLLs have not yet been tested in an installed game. This does not guarantee compatibility with all third-party mods.

Installation: close Metro, extract the ZIP for your language and replace only the previous Moral Tracker DLL next to metro.exe. Keep your customized INI or use the included one. Do not overwrite another mod's dinput8.dll.

## Verification

Both Windows x64 Release builds passed native regression tests including real DirectInput ANSI/Unicode objects, recursive-call handling, window readiness, DX11 WARP hook activation and swap-chain changes. Each DLL was independently rebuilt byte-for-byte; the PE hardening, localization, absence of diagnostic code/markers and old EXE hashes, ZIP contents and identical INI settings were verified. DX11 main-campaign HUD only. Unsigned DLLs; do not disable security protections.

Source commit: [{commit[:12]}](https://github.com/{REPO}/commit/{commit}) (diagnostic predecessor [{BASE[:12]}](https://github.com/{REPO}/commit/{BASE}))  
Build and verification: https://github.com/{REPO}/actions/runs/{run}

ZIP SHA-256:
- DE: `{digests["DE"]}`
- EN: `{digests["EN"]}`
"""
    Path("universal-v115-release-notes.md").write_text(note, encoding="utf-8")
    # Repeat absence check immediately before creation. Do not edit other tags.
    missing(f"releases/tags/{TAG}")
    missing(f"git/ref/tags/{TAG}")
    gh("release", "create", TAG, *(NAMES[lang] for lang in LANGUAGES), "--repo", REPO,
       "--target", commit, "--title", "Metro Moral Tracker Ingame v1.1.5 — Universal DE / EN",
       "--notes-file", "universal-v115-release-notes.md", "--latest=false")
    release = get(f"releases/tags/{TAG}")
    require(not release["prerelease"] and not release["draft"] and release["tag_name"] == TAG, "Wrong release status")
    assets = {asset["name"]: asset for asset in release["assets"]}
    require(set(assets) == set(NAMES.values()), "Published wrong asset set")
    for lang in LANGUAGES:
        asset = assets[NAMES[lang]]
        require(asset["size"] == sizes[lang] and asset["digest"] == "sha256:" + digests[lang], "Published asset discrepancy")
        print("Verified exact tested ZIP", asset["browser_download_url"], asset["digest"])
    require(get(f"git/ref/tags/{TAG}")["object"]["sha"] == commit, "Wrong tag target")
    print("Verified separate v1.1.5 release", release["html_url"])


if __name__ == "__main__":
    main()
