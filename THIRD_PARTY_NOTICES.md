# Third-party notices

Metro Moral Tracker is a separately developed companion application. It contains no copy of the game executable, game assets or save files.

The Windows standalone executable is packaged with:

- **CPython 3.13.12**, Python Software Foundation License and applicable notices: https://docs.python.org/3.13/license.html
- **Tcl/Tk**, bundled with the Windows Python distribution: https://www.tcl-lang.org/software/tcltk/license.html
- **PyInstaller 6.22.3**, including its bootloader and special distribution exception: https://pyinstaller.org/en/stable/license.html

The build uses the official Python and PyPI distributions. Bundled third-party components keep their own licenses. Available license documents from those distributions are included under `licenses/` in the packaged application. The build toolchain versions are listed in `requirements-build.txt`.

The in-game DLL embeds **Inter** (SIL Open Font License 1.1), **Dear ImGui v1.91.9b** (MIT) and **MinHook v1.3.4** (BSD 2-clause with third-party notices). The in-game ZIP includes their license texts. See [ingame/README.md](ingame/README.md).

Metro and Metro: Last Light Redux are names of their respective rights holders. This project is unofficial and not affiliated with or endorsed by them.
