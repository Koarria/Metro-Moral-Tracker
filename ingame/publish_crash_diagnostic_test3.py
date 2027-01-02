"""Create only the dedicated prerelease, preserving the verified build bytes."""
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import zipfile

REPO = "Koarria/Metro-Moral-Tracker"
TAG = "ingame-crash-diagnostic-en-v1.1.4-test3"
NAME = "Metro_Moral_Tracker_Ingame_Crash_Diagnostic_EN_Test3.zip"
BASE = "5c08c4d48bf6d5ed8f1c4a44d2d3a9b85cedd4c4"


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
    artifact = int(os.environ["ARTIFACT_ID"])
    digest = os.environ["ARTIFACT_DIGEST"].removeprefix("sha256:").lower()
    require(len(digest) == 64 and all(c in "0123456789abcdef" for c in digest), "Invalid artifact digest")
    meta = get(f"actions/artifacts/{artifact}")
    require(meta["name"] == NAME and meta["digest"] == "sha256:" + digest
            and not meta["expired"] and meta["workflow_run"]["id"] == run
            and meta["workflow_run"]["head_sha"] == commit, "Artifact provenance mismatch")
    data = gh("api", f"repos/{REPO}/actions/artifacts/{artifact}/zip")
    if hashlib.sha256(data).hexdigest() != digest:
        with zipfile.ZipFile(io.BytesIO(data)) as wrapper:
            require(wrapper.namelist() == [NAME], "Unexpected artifact wrapper")
            data = wrapper.read(NAME)
    require(hashlib.sha256(data).hexdigest() == digest and len(data) == meta["size_in_bytes"], "Artifact bytes changed")
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        require(sorted(z.namelist()) == ["MetroMoralTracker.ini", "dinput8.dll"] and z.testzip() is None,
                "Unexpected package content")
    Path(NAME).write_bytes(data)
    note = f"""# English crash diagnostic — Test 3

**Temporary diagnostic build for Steam testing first, then Epic crash investigation. Not intended for regular gameplay.**

Based on Crash Diagnostic Test 2 [{BASE[:7]}](https://github.com/{REPO}/commit/{BASE}). On Epic, Test 2 logged repeated DirectInput8Create forwarding entries from the same thread, without a return and before graphics initialization. This strongly suggests reentry but does not identify the upstream component.

## Changes
- Load the system DirectInput DLL using an absolute path and restricted dependency search. Verify its loaded path and that the resolved exports belong to executable memory in that system image.
- Guard same-thread reentry during resolution and forwarding. For nested ordinary ANSI/Unicode DirectInput8 creation, attempt the actual system class factory plus interface Initialize; return a real initialized object or a genuine HRESULT failure. Further reentry is blocked. No fake object, no fake success, no executable/system patches or removal of other hooks. Unsupported aggregation is rejected only on the alternate path.
- Microsoft's [DirectInput8Create documentation](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416756(v=vs.85)) describes object creation plus Initialize as an equivalent route. The explicit in-process factory export is used for this narrow loader fallback to avoid changing the game's COM apartment; Microsoft recommends the COM manager for ordinary COM clients. Verified here with real Windows ANSI/Unicode objects and controlled recursion. It remains experimental on Epic.
- Only a successful outermost call returning an object may schedule the delayed runtime. The Test 2 window readiness, three graphics discovery probes, probe-only Present hooks, and grouped activation remain.
- Additional bounded checkpoints report system module/export validation, fixed request interface/version indicators, recursive entries, alternate creation results and module indicators before input forwarding. No paths or raw addresses.
- Existing HUD, catalog, scoring, memory validation, settings and English text remain unchanged. No fixed executable hash.

## How to test
1. Close Metro. Test without other mods; never remove original Windows/game files.
2. Extract the ZIP and copy `dinput8.dll` next to `metro.exe`, replacing the previous Moral Tracker DLL. Keep your existing tracker INI (or use the supplied one if none exists).
3. Steam: reach the menu, load a main campaign checkpoint if possible and verify HUD, game controls and F9/F10. Epic startup test later: reaching the menu and exiting is sufficient.
4. After exiting or crashing, open **MetroMoralTracker-Diagnostic.txt** in the game folder (fallback: **%TEMP%**). Copy its contents for the developer. If no fresh TXT exists, just say so. No Windows crash report is requested.

Privacy: fixed checkpoint labels, status codes, relative time, thread IDs, DirectInput version/interface/aggregation categories, and fixed module categories only. No account data, paths, game addresses, chapter names, scores, saves, executable bytes, Windows crash reports or dumps are collected. No network transmission. Each launch replaces the previous report. Early loader/report-writing failure may leave no log. Logging can affect timing. No guarantee of Epic or arbitrary mod compatibility.

Built for Windows x64 Release with existing hardening, pinned libraries, real DirectInput regression tests and controlled reentry, window readiness, WARP deferred hook activation, durable logging and independent reproducible build comparison. Actual Test 3 Steam/Epic gameplay remains pending. Unsigned DLL; do not disable security protections.

Source commit: [{commit[:12]}](https://github.com/{REPO}/commit/{commit})  
Build and verification: https://github.com/{REPO}/actions/runs/{run}  
ZIP SHA-256 (download integrity): `{digest}`
"""
    Path("diagnostic-release-notes.md").write_text(note, encoding="utf-8")
    missing(f"releases/tags/{TAG}")
    missing(f"git/ref/tags/{TAG}")
    gh("release", "create", TAG, NAME, "--repo", REPO, "--target", commit,
       "--title", "Metro Moral Tracker Ingame 1.1.4 - EN Crash Diagnostic Test 3",
       "--notes-file", "diagnostic-release-notes.md", "--prerelease", "--latest=false")
    release = get(f"releases/tags/{TAG}")
    require(release["prerelease"] and not release["draft"] and release["tag_name"] == TAG, "Wrong release status")
    asset = release["assets"]
    require(len(asset) == 1 and asset[0]["name"] == NAME and asset[0]["size"] == len(data)
            and asset[0]["digest"] == "sha256:" + digest, "Published release asset discrepancy")
    require(get(f"git/ref/tags/{TAG}")["object"]["sha"] == commit, "Wrong tag target")
    print("Verified separate diagnostic prerelease", release["html_url"])
    print("Verified exact tested ZIP", asset[0]["browser_download_url"], asset[0]["digest"])


if __name__ == "__main__":
    main()
