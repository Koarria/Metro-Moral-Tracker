Metro: Last Light Redux - Compatibility diagnostic v1.1.0 (Steam test build)

This standalone Windows x64 tool checks whether the running game might
be compatible with Metro Moral Tracker. It is not the overlay or a mod installer.

HOW TO USE
1. Extract the ZIP.
2. Start Metro: Last Light Redux and load a campaign checkpoint (not the menu).
3. Leave the game running, Alt+Tab, then double-click
   MetroLL_Compatibility_Diagnostic.exe and click OK.
4. Save MetroLL_Compatibility_Report_v1.1.0.txt (the desktop is suggested).
5. Open that TXT file, press Ctrl+A then Ctrl+C, and paste the contents
   for the mod developer. You do not need to send the file or the game EXE.

The tool finds metro.exe automatically. It does not work with the original
non-Redux game (MetroLL.exe). No Python, .NET installation, admin privileges
or internet connection are needed. It reads the local executable and only
requests query/read access to the running metro.exe. It never writes to the
game, injects a DLL, executes a game function, changes memory permissions,
reads save files, or uploads data. Only specific compatibility structures
are inspected; no general heap scan or memory dump is made.

The text report contains SHA-256, PE information, static and live code
signature results, candidate relative addresses and layout test results.
It does not contain executable bytes, absolute memory addresses, paths,
personal/account information, scores, records or chapter names. Inspect the
report before sharing it.

If Windows or your antivirus flags the tool, stop and contact the developer.
Do not disable your security protections.

A matching runtime layout does not guarantee overlay compatibility. The
graphics hooks are not installed or tested. This is a test build for Steam
before collecting Epic/GOG reports.
