# Build and verification

The public release is produced by [GitHub Actions](https://github.com/Koarria/Metro-Moral-Tracker/actions/workflows/build.yml) from the exact published source revision. The build uses a Windows x64 hosted runner, CPython 3.13.12 and the pinned PyPI toolchain in `requirements-build.txt`. There are no additional game files or proprietary build inputs.

## Inspect or rebuild locally

Use Windows x64 with official [CPython 3.13.12](https://www.python.org/downloads/) and Tkinter, and an Internet connection for fetching the build packages:

1. Download the source archive of the desired GitHub release or check out its tag.
2. Open PowerShell in the extracted project directory.
3. Run:

```powershell
python --version
python build_exe.py
```

Alternatively use `Build_EXE.cmd` with that Python version installed. The script creates an isolated venv, installs the pinned build dependencies from PyPI, runs the unit tests and GUI self-test, packages a single x64 Windows GUI EXE without UPX compression, checks its PE header and runs the EXE itself with `--self-test`. Publication requires success at each stage. The actual game is not required for these tests.

Output: `Fertig\Metro_Moral_Tracker.exe` and `Fertig\SHA256SUMS.txt`.

For source-only checks:
```powershell
python -m unittest discover -v
python live_tracker.py --self-test
```

The GUI self-test checks embedded data and measures task layout at all three target presets for all 30 chapters (90 combinations), and verifies that changing UI scale leaves the tracker state unchanged. It does not replace live testing against a supported game installation.

## Verify the published executable

Download both the EXE and `SHA256SUMS.txt` from the same GitHub release. Compare:

```powershell
Get-FileHash .\Metro_Moral_Tracker.exe -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
```

The hashes should match (case-insensitive). `BUILD_INFO.txt` identifies the source commit, workflow run and toolchain. Inspect that run's logs for the build and self-tests. Check out the corresponding tag to review and independently rebuild the code. A rebuild need not be byte-for-byte identical because Windows packaging and runner environments can differ.

## Future releases (maintainer)

Update `VERSION` and `CHANGELOG.md` together with the code; push to `main`. GitHub Actions builds and tests every pushed revision and creates a new release/tag only if that version does not already exist. Existing releases are never replaced. Pull requests are tested but do not publish. If a release build fails, fix the cause and rerun before publishing. Build artifacts are retained for 30 days; published release assets are separate.
