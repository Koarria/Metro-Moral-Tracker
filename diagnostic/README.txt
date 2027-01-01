Metro: Last Light Redux - Compatibility diagnostic v1.0.0

This is a small standalone Windows x64 tool for investigating whether the
Epic Games or GOG edition might work with Metro Moral Tracker.
It does NOT install or modify the overlay.

HOW TO USE
1. Extract the ZIP and close the game.
2. Double-click MetroLL_Compatibility_Diagnostic.exe.
3. Click OK, open the Last Light Redux installation folder and select metro.exe.
   Do not select MetroLL.exe (the original non-Redux game).
4. Save the text file (MetroLL_Compatibility_Report.txt).
5. Send ONLY the text report to the mod developer.

No Python, .NET installation, administrator privileges or game launch is needed.
The diagnostic reads the selected file on disk. It does not execute or change
the game, inspect running processes, access save files, or connect to a server.
The report only contains the SHA-256, file size, PE information, known static
import indicators and candidate relative locations, not the game itself or
your local installation path. Inspect the text report before sharing it.

If Windows or your antivirus flags the tool, stop and contact the developer.
Do not disable your security protections.

A matching static layout is not a guarantee of in-game compatibility.
The report is an initial diagnostic; a game test is still required.

Source: https://github.com/Koarria/Metro-Moral-Tracker/tree/test/epic-gog-diagnostic
