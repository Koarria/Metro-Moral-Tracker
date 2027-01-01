import hashlib, io, json, os, pathlib, subprocess, zipfile

REPO = "Koarria/Metro-Moral-Tracker"
RUN = 53150506875
SOURCE = "a0cb718fe4fead0c2b9c0201735c808efe79127e"
TAG = "ingame-v1.1.4"
RELEASE_ID = 502643589
OLD_BODY_SHA = "ec5ee09543380c97aa4de0dc3bdae879a798bc34c0a91bfba58ca565958bcd4c"
OLD_ASSETS = {"BUILD_INFO.txt":[966048666,"sha256:a2f55b75bd7aca3a540bfe17b7b6dee6495f12851cd7cf3c96bd0ad7b317c571",532],"Metro_Moral_Tracker_Ingame_DE.zip":[966048670,"sha256:cb94a689df7a2eb993bcb39afb7e78abcce2b61cbceec1afc6f71dad2f8e2074",701708],"Metro_Moral_Tracker_Ingame_EN.zip":[966048664,"sha256:46c06440425cf9c18da5fe977527dae7a9caaa80eda87a476e812a5b186ee61b",700111],"SECURITY-DE.txt":[966048665,"sha256:e7b7912fb73b4657d1e17c6e9c019b6efca3de57025709fde56b26f48259962f",421],"SECURITY-EN.txt":[966048721,"sha256:eb64f9ac24f98e3c763030445e0915a85b1bc64c36887cf8c0e1750ae7e50adc",424],"SHA256SUMS.txt":[966048663,"sha256:d09f1ae2b3e118da5ae897a5f84aea1124bdb3b9b5b6f8c52a6dc2d6ce682b37",202]}
NEW_ASSETS = [{"id":18406661106,"name":"Metro_Moral_Tracker_Ingame_Universal_DE_Test1.zip","sha":"1b30fde61ddd6e46d9002cb7d37503c9f98e0cd8c1af3d74b0472b6b7b761f31","size":696111},{"id":18405742582,"name":"Metro_Moral_Tracker_Ingame_Universal_EN_Test1.zip","sha":"79a42026511dbc3961e5515ef050ceb325f81670cde84c47a480b8a24c3dd039","size":695208}]
NOTE = "## Universal builds – Steam tested / Universal-Versionen – unter Steam getestet\r\n\r\n| Language / Sprache | Download |\r\n| --- | --- |\r\n| Deutsch | [Universal DE Test 1](https://github.com/Koarria/Metro-Moral-Tracker/releases/download/ingame-v1.1.4/Metro_Moral_Tracker_Ingame_Universal_DE_Test1.zip) |\r\n| English | [Universal EN Test 1](https://github.com/Koarria/Metro-Moral-Tracker/releases/download/ingame-v1.1.4/Metro_Moral_Tracker_Ingame_Universal_EN_Test1.zip) |\r\n\r\n**EN:** These additional builds remove the fixed game EXE hash and storefront checks, while retaining runtime compatibility and safe memory-reading checks. Confirmed working on Steam by the mod developer. Matching Epic diagnostic results are promising; actual Epic gameplay with these builds and GOG compatibility remain unverified. Only the DLL and INI are included. Install one language only; close Metro and replace only your own tracker DLL, keeping your existing INI. Do not overwrite another mod's DLL.\r\n\r\n**DE:** Diese zusätzlichen Builds entfernen die feste Spiel-EXE-Hashprüfung und Plattformprüfungen. Die Laufzeit- und Speicherprüfungen bleiben erhalten. Die Funktion unter Steam wurde vom Mod-Entwickler bestätigt. Die Epic-Diagnose stimmt überein; praktische Epic- und GOG-Tests stehen noch aus. Enthalten sind nur DLL und INI. Nur eine Sprache installieren; Spiel schließen, nur die eigene Tracker-DLL ersetzen und die vorhandene INI behalten. Keine fremde DLL überschreiben.\r\n\r\nOriginal, unchanged ZIP bytes from [successful GitHub Actions build 53150506875](https://github.com/Koarria/Metro-Moral-Tracker/actions/runs/53150506875), commit [`a0cb718`](https://github.com/Koarria/Metro-Moral-Tracker/commit/a0cb718fe4fead0c2b9c0201735c808efe79127e). Both builds passed 10/10 automated tests and independent second-build checks. The existing original Steam-specific downloads and their verification files below are unchanged.\r\n\r\nUniversal ZIP SHA-256 (download integrity only):\r\n- `Metro_Moral_Tracker_Ingame_Universal_DE_Test1.zip`: `1b30fde61ddd6e46d9002cb7d37503c9f98e0cd8c1af3d74b0472b6b7b761f31`\r\n- `Metro_Moral_Tracker_Ingame_Universal_EN_Test1.zip`: `79a42026511dbc3961e5515ef050ceb325f81670cde84c47a480b8a24c3dd039`\r\n\r\n---\r\n\r\n"

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def gh(*args, payload=None):
    return subprocess.check_output(["gh", *args], input=payload)

def get(path):
    return json.loads(gh("api", "repos/" + REPO + "/" + path))

def sha(data):
    return hashlib.sha256(data).hexdigest()

def validate_release(release):
    require(release["id"] == RELEASE_ID and release["tag_name"] == TAG and
            not release["draft"] and not release["prerelease"], "Unexpected target release")
    by_name = {asset["name"]: asset for asset in release["assets"]}
    require(len(by_name) == len(release["assets"]), "Duplicate release asset names")
    expected = set(OLD_ASSETS) | {a["name"] for a in NEW_ASSETS}
    require(set(by_name) <= expected, "Unexpected release asset; abort without replacing anything")
    for name, metadata in OLD_ASSETS.items():
        a = by_name.get(name)
        require(a and [a["id"], a["digest"], a["size"]] == metadata,
                "Original asset changed: " + name)
    for a in NEW_ASSETS:
        existing = by_name.get(a["name"])
        if existing:
            require(existing["digest"] == "sha256:" + a["sha"] and existing["size"] == a["size"],
                    "Existing universal asset differs; refusing to overwrite " + a["name"])
    body = release["body"]
    original = body[len(NOTE):] if body.startswith(NOTE) else body
    require(sha(original.encode("utf-8")) == OLD_BODY_SHA,
            "Release description changed concurrently; refusing to edit")
    return by_name, original

require(os.environ["GITHUB_REPOSITORY"] == REPO, "Unexpected repository")
run = get(f"actions/runs/{RUN}")
require(run["head_sha"] == SOURCE and run["status"] == "completed" and
        run["conclusion"] == "success", "Source build not verified")
release = get(f"releases/tags/{TAG}")
old_names, original = validate_release(release)
require(not release.get("immutable"), "Release is immutable")
path = pathlib.Path("publish-verified")
path.mkdir(exist_ok=True)
for a in NEW_ASSETS:
    meta = get(f"actions/artifacts/{a['id']}")
    require(meta["name"] == a["name"] and meta["digest"] == "sha256:" + a["sha"]
            and meta["size_in_bytes"] == a["size"] and not meta["expired"]
            and meta["workflow_run"]["id"] == RUN
            and meta["workflow_run"]["head_sha"] == SOURCE,
            "Unexpected artifact metadata")
    data = gh("api", f"repos/{REPO}/actions/artifacts/{a['id']}/zip")
    # Single-file upload-artifact may be returned directly or in a zip wrapper.
    # Never accept changed bytes, and never extract arbitrary paths.
    if sha(data) != a["sha"]:
        with zipfile.ZipFile(io.BytesIO(data)) as wrapper:
            require(wrapper.namelist() == [a["name"]], "Unexpected artifact wrapper")
            data = wrapper.read(a["name"])
    require(sha(data) == a["sha"] and len(data) == a["size"], "Artifact digest or size mismatch")
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        require(sorted(z.namelist()) == ["MetroMoralTracker.ini", "dinput8.dll"]
                and z.testzip() is None, "Unexpected ZIP entries or corruption")
    (path / a["name"]).write_bytes(data)
    print("Verified original build archive:", a["name"], a["sha"], flush=True)

# Check again immediately before publication; only add missing files, never clobber.
before = get(f"releases/tags/{TAG}")
existing, original = validate_release(before)
missing = [str(path / a["name"]) for a in NEW_ASSETS if a["name"] not in existing]
if missing:
    gh("release", "upload", TAG, *missing, "--repo", REPO)
updated = get(f"releases/tags/{TAG}")
after, original = validate_release(updated)
require(all(a["name"] in after for a in NEW_ASSETS), "Missing new release asset")
require(len(after) == len(OLD_ASSETS) + len(NEW_ASSETS), "Unexpected asset count")
if not updated["body"].startswith(NOTE):
    payload = json.dumps({"body": NOTE + original}).encode("utf-8")
    gh("api", "--method", "PATCH", f"repos/{REPO}/releases/{RELEASE_ID}", "--input", "-", payload=payload)
finish = get(f"releases/tags/{TAG}")
names, original = validate_release(finish)
require(finish["body"] == NOTE + original, "Release notes failed verification")
require(len(names) == len(OLD_ASSETS) + len(NEW_ASSETS) and all(a["name"] in names for a in NEW_ASSETS),
        "Release asset verification failed")
for a in NEW_ASSETS:
    print("Published verified asset:", names[a["name"]]["browser_download_url"], names[a["name"]]["digest"])
print("Original six release assets and prior notes preserved.")
