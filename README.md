# Metro Moral Tracker

A read-only desktop companion for **Metro: Last Light Redux** on Windows. Track your moral points during the main campaign, see the current chapter's progress, and optionally reveal its moral-event checklist.

**[Download the latest Windows release](https://github.com/Koarria/Metro-Moral-Tracker/releases/latest)** · [Deutsche Anleitung](README.de.md) · [Build from source](BUILD.md)

[![Windows build](https://github.com/Koarria/Metro-Moral-Tracker/actions/workflows/build.yml/badge.svg)](https://github.com/Koarria/Metro-Moral-Tracker/actions/workflows/build.yml)

## Features

- Live signed moral point total, positive and negative points, and the 110-point threshold.
- Automatic chapter recognition with English / German chapter names; manual selection as a fallback.
- Chapter progress: points earned, catalog maximum, penalties and remaining optimistic points.
- Optional spoiler checklist for the current chapter, with visual status for collected or negative events. Hidden at startup; choose whether to reveal or hide it on chapter changes.
- Event details, chapter overview and always-on-top desktop mode. This is not an in-game overlay.
- UI scaling presets: 1080p (100%), 1440p (133%), 2160p (200%) — one standalone EXE.

## Installation and use

1. Download `Metro_Moral_Tracker.exe` from **Releases**. No separate Python or installation into the game directory is required.
2. Run the EXE and start Metro: Last Light Redux (or run the tracker while the game is already running).
3. Load a main campaign save or start a new campaign. The tracker detects the supported game process automatically.
4. Use **Oberfläche** to select the interface size. The preset applies immediately; 1080p is the startup default. The scaling multiplier is relative to the original interface and does not change Windows display settings.
5. Use **Spoiler anzeigen** to reveal the current chapter's tasks, if desired. **Spoiler bei Kapitelwechsel** controls default visibility on chapter changes.

The interface and task hints are currently in German. Windows 11 x64 and the following Steam build are supported. Other releases, DLCs and game versions are not verified.

## Compatibility and accuracy

The supported `metro.exe` SHA-256 is:

`8b16746b2786ea3de533c8aec6fddb96de72633ef0b4234f6eb0eed1509adb31`

The ending threshold of **110** was derived from the verified game's ending check. Positive opportunities in the main campaign catalog total 202 points across 30 chapters, 150 distinct IDs and 151 script instances; this does not prove that every opportunity can be collected in one playthrough. Some task descriptions are inferred from published guides and internal identifiers, and their exact triggers have not all been independently playtested. The displayed forecast is an optimistic upper bound, not a guarantee of the ending. See [sources and QA](QUELLEN_UND_QA.md).

## Privacy and security

The tracker runs externally, requests only process query/read rights (`0x0410`), and uses Windows read-only process APIs. It does not write game memory, inject code, alter saves or use the network at runtime. It does not create tracker log files or persist spoiler/UI scaling preferences. The single-file Windows EXE temporarily extracts its bundled Python runtime. It is not digitally signed; do not disable security protections to run it.

The release is built automatically on GitHub Actions, with automated tests, a frozen-EXE self-test, SHA-256 and source revision information. Verification instructions are in [BUILD.md](BUILD.md).

## Source availability

The source is publicly visible for inspection and local build verification. No general open-source license or permission for redistribution/modification of this project's code is granted at present. The packaged application may be downloaded and used. Third-party components retain their own licenses; see [third-party notices](THIRD_PARTY_NOTICES.md).

Unofficial fan-made companion; not affiliated with the game developers or publishers.
