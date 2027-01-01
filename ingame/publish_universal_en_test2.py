"""Create only the dedicated prerelease, preserving the verified build bytes."""
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import zipfile

REPO = "Koarria/Metro-Moral-Tracker"
TAG = "ingame-universal-en-v1.1.4-test2"
NAME = "Metro_Moral_Tracker_Ingame_Universal_EN_Test2.zip"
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
    note = f"""# Universal English Test 2 — no diagnostic logging

English test build of Metro Moral Tracker Ingame 1.1.4 for Metro: Last Light Redux. Based on the Steam-tested [Crash Diagnostic Test 2](https://github.com/{REPO}/commit/{BASE}), with the same delayed startup, probe-only Present/Present1 hooks, and batched activation, but **without the diagnostic logger, diagnostic counters, or status snapshots in the compiled DLL**. No diagnostic TXT is created. Existing TXT files are not changed.

- Starts after successful DirectInput initialization and a stable visible own-process window.
- No global DXGI factory or swap-chain creation hooks; retains all three graphics discovery paths.
- Applies queued hooks once; forwards without overlay rendering if activation reports an error.
- No fixed executable hash or storefront check. Live-code and memory-layout checks remain.
- Existing HUD, English text, moral tracker logic, keys and settings are unchanged.

To install, close Metro and extract `dinput8.dll` next to `metro.exe`, replacing the previous Moral Tracker DLL. Use the supplied INI or keep your existing tracker INI. Test without other mods first.

The prior diagnostic build ran successfully on Steam; this exact logging-free build passes native automated verification but still needs a practical game test. Epic and GOG compatibility are not confirmed. DX11 main-campaign HUD only. MinHook still modifies presentation entry points, and the probe-only path might miss a graphics implementation. Unsigned DLL; do not disable security protections.

Source commit: [{commit[:12]}](https://github.com/{REPO}/commit/{commit})  
Build and verification: https://github.com/{REPO}/actions/runs/{run}  
ZIP SHA-256 (download integrity): `{digest}`
"""
    Path("universal-test2-release-notes.md").write_text(note, encoding="utf-8")
    missing(f"releases/tags/{TAG}")
    missing(f"git/ref/tags/{TAG}")
    gh("release", "create", TAG, NAME, "--repo", REPO, "--target", commit,
       "--title", "Metro Moral Tracker Ingame 1.1.4 - Universal EN Test 2",
       "--notes-file", "universal-test2-release-notes.md", "--prerelease", "--latest=false")
    release = get(f"releases/tags/{TAG}")
    require(release["prerelease"] and not release["draft"] and release["tag_name"] == TAG, "Wrong release status")
    asset = release["assets"]
    require(len(asset) == 1 and asset[0]["name"] == NAME and asset[0]["size"] == len(data)
            and asset[0]["digest"] == "sha256:" + digest, "Published release asset discrepancy")
    require(get(f"git/ref/tags/{TAG}")["object"]["sha"] == commit, "Wrong tag target")
    print("Verified separate Universal EN Test 2 prerelease", release["html_url"])
    print("Verified exact tested ZIP", asset[0]["browser_download_url"], asset[0]["digest"])


if __name__ == "__main__":
    main()
