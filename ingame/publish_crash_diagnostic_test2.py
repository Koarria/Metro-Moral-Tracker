"""Create only the dedicated prerelease, preserving the verified build bytes."""
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import zipfile

REPO = "Koarria/Metro-Moral-Tracker"
TAG = "ingame-crash-diagnostic-en-v1.1.4-test2"
NAME = "Metro_Moral_Tracker_Ingame_Crash_Diagnostic_EN_Test2.zip"
BASE = "eba6668404855c4b52628a5d8e2fcbce932b1719"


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
    note = f"""# English crash diagnostic — Test 2

**Temporary diagnostic build for Steam testing first, then Epic crash investigation. Not intended for regular gameplay.**

Based on Crash Diagnostic Test 1 [{BASE[:7]}](https://github.com/{REPO}/commit/{BASE}). Test 1 stopped logging during the first global DXGI factory-hook activation while the original DirectInput call was also in progress. That is a clue, not definitive proof of the crash cause.

## Changes
- Start the background runtime only after a successful original DirectInput8Create call. Require a live-code reference and a visible, sufficiently sized own-process window observed continuously for at least one second. Timeout after five minutes without installing hooks.
- Do not install global DXGI factory or swap-chain creation hooks. Retain the DX11 legacy, DX11 flip and DX12 discovery probes; prepare only Present and Present1 methods in executable image memory.
- Release all probe objects before applying queued hooks in one MinHook activation pass. If activation reports an error, do not retry or remove potentially active trampolines; any partially installed detours forward without drawing.
- Report each preparation and activation stage, fixed target-module categories, and bounded post-activation status snapshots showing whether presentation and drawing were observed.
- No changes to the moral tracker logic, catalog, INI or display language. No fixed executable hash. No special support for third-party mods.

## How to test
1. Close Metro. Test without other mods; never remove original Windows/game files.
2. Extract the ZIP and copy `dinput8.dll` next to `metro.exe`, replacing the previous Moral Tracker DLL. Keep your existing tracker INI (or use the supplied one if none exists).
3. Start Metro. If possible load a main campaign checkpoint, test F9/F10, and play briefly. Verify the HUD after loading and any graphics change you normally use.
4. After exiting or crashing, open **MetroMoralTracker-Diagnostic.txt** in the game folder. If absent, check **%TEMP%** in File Explorer. Copy its contents for the developer. If no fresh TXT exists, just say so.
5. Return to the regular tracker after testing.

Privacy: fixed checkpoint labels, status codes, relative time, thread IDs and fixed module categories only. No account data, paths, game addresses, chapter names, scores, saves, executable bytes, Windows crash reports or dumps are collected. No network transmission. Each launch replaces the previous report. A failure before the first export or a report-writing failure may leave no log. Logging can affect timing. MinHook still modifies presentation entry points and may suspend threads; this experimental change does not guarantee a crash fix or compatibility with all render implementations.

Built for Windows x64 Release with existing hardening, pinned libraries, native regression tests (including window readiness and WARP deferred hook activation), abrupt-termination logging and independent reproducible build comparison. Actual Steam and Epic gameplay testing remains pending. Unsigned DLL; do not disable security protections.

Source commit: [{commit[:12]}](https://github.com/{REPO}/commit/{commit})  
Build and verification: https://github.com/{REPO}/actions/runs/{run}  
ZIP SHA-256 (download integrity): `{digest}`
"""
    Path("diagnostic-release-notes.md").write_text(note, encoding="utf-8")
    missing(f"releases/tags/{TAG}")
    missing(f"git/ref/tags/{TAG}")
    gh("release", "create", TAG, NAME, "--repo", REPO, "--target", commit,
       "--title", "Metro Moral Tracker Ingame 1.1.4 - EN Crash Diagnostic Test 2",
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
