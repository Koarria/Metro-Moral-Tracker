"""Create only the dedicated prerelease, preserving the verified build bytes."""
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import zipfile

REPO = "Koarria/Metro-Moral-Tracker"
TAG = "ingame-crash-diagnostic-en-v1.1.4-test1"
NAME = "Metro_Moral_Tracker_Ingame_Crash_Diagnostic_EN_Test1.zip"
BASE = "a0cb718fe4fead0c2b9c0201735c808efe79127e"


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
    note = f"""# English crash diagnostic — Test 1

**Temporary diagnostic build for Steam testing first, then Epic crash investigation. Not intended for regular gameplay.**

Based on the Steam-tested Universal Test 1 commit [{BASE[:7]}](https://github.com/{REPO}/commit/{BASE}). Existing game logic, HUD, runtime safety checks and graphics discovery paths are retained; this build adds bounded, immediately flushed diagnostic checkpoints. No fixed game EXE hash.

## How to test
1. Close Metro. Temporarily remove the other mods' DLLs if installed; keep original game files. Back up your existing Moral Tracker DLL.
2. Extract the ZIP and copy `dinput8.dll` next to `metro.exe`. Keep your existing tracker INI (or use the supplied one if none exists). Do not overwrite another mod's DLL.
3. Move any old diagnostic TXT report elsewhere. Launch Metro; if possible load a main campaign checkpoint and test F9/F10.
4. After exiting or crashing, open **MetroMoralTracker-Diagnostic.txt** in the game folder. If absent, check **%TEMP%** in File Explorer. Copy the text for the mod developer. If no fresh report exists, report that and, if available, the Windows Application error's faulting module and exception code.
5. Restore the normal tracker DLL after testing.

The report logs startup, DirectInput forwarding, live references, DXGI/MinHook installation, DX11 legacy and flip probes, DX12 discovery probe, first Present/HUD drawing and validated tracker sample milestones. It reports fixed labels, relative time, thread IDs, selected API result codes and fixed module indicators. No account data, installation paths, game addresses, chapter names, scores, save contents, executable bytes or dumps are recorded. No network transmission. The report begins outside DllMain; an earlier loader failure may leave no report. A log's final line is not conclusive proof of cause, since threads run concurrently and logging can affect timing. Each fresh launch replaces the previous report. Review the report before sharing.

Built for Windows x64 Release with existing hardening, pinned libraries, native regression tests, an abrupt-termination logging test and independent reproducible build comparison. The actual Steam/Epic gameplay test is still pending. Unsigned DLL; do not disable security protections.

Source commit: [{commit[:12]}](https://github.com/{REPO}/commit/{commit})  
Build and verification: https://github.com/{REPO}/actions/runs/{run}  
ZIP SHA-256 (download integrity): `{digest}`
"""
    Path("diagnostic-release-notes.md").write_text(note, encoding="utf-8")
    missing(f"releases/tags/{TAG}")
    missing(f"git/ref/tags/{TAG}")
    gh("release", "create", TAG, NAME, "--repo", REPO, "--target", commit,
       "--title", "Metro Moral Tracker Ingame 1.1.4 - EN Crash Diagnostic Test 1",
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
