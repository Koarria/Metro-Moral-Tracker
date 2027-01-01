Metro: Last Light Redux - Compatibility diagnostic v1.2.0 (Steam test build)

Standalone Windows x64 tool for investigating other builds of Metro:
Last Light Redux. It is not the overlay or a mod installer.

HOW TO USE
1. Extract the ZIP.
2. Start Metro: Last Light Redux. Load a campaign checkpoint, preferably
   where you have already earned moral points (not the main menu).
3. Leave the game running. Alt+Tab, double-click
   MetroLL_Compatibility_Diagnostic.exe and click OK.
4. Wait for the analysis (the extended search may take a little while).
5. Save MetroLL_Compatibility_Report_v1.2.0.txt. Open it, press Ctrl+A
   then Ctrl+C, and paste the contents for the mod developer.

The tool finds metro.exe automatically. No Python, .NET installation,
administrator privileges or network connection are needed. It only
requests query/read access. It never writes to the game, runs a game
function, injects a DLL, changes memory permissions, reads save files or
uploads anything. No general heap scan or memory dump is made.

The report includes the SHA-256, PE metadata, static and live code
signatures, relative root and structure offsets, validation results,
bounded search coverage, loaded graphics/platform library indicators
and the availability of specific named API exports. Actual chapter names,
event IDs, scores, records, executable bytes, absolute addresses, module
paths and account information are NOT included. Inspect before sharing.

Extended discovery is heuristic, limited to code-derived roots and bounded
object reads. A nonempty ledger with moral-event identifier evidence and
three matching samples is stronger than an empty array or coincidental
pointer. Multiple candidate layouts can refer to the same data. The report
does not guarantee compatibility or test presentation/rendering hooks.

If Windows or your antivirus flags the tool, stop and contact the developer.
Do not disable your security protections. This is a Steam test build
before collecting Epic/GOG reports.
