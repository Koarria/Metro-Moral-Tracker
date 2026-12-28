"""Check that the two language catalogs keep identical event mechanics."""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
QUOTE = r'"(?:[^"\\]|\\.)*"'
TASK = re.compile(r'^\{('+QUOTE+'),('+QUOTE+r'),(-?\d+),(\d+),METRO_TEXT\(('+QUOTE+'),('+QUOTE+r')\),('+QUOTE+r')\},$', re.M)
NOTE = re.compile(r'^\{('+QUOTE+r'),METRO_TEXT\(('+QUOTE+'),('+QUOTE+r')\)\},$', re.M)


def check():
    catalogs = [json.loads((ROOT / fn).read_text(encoding="utf-8"))
                for fn in ("moral_hints.json", "moral_hints.en.json")]
    de, en = catalogs
    base = json.loads((ROOT / "chapter_catalog.json").read_text(encoding="utf-8"))
    assert de["exe_sha256"] == en["exe_sha256"] == base["exe_sha256"]
    assert len(de["events"]) == len(en["events"]) == len(base["events"]) == 150
    assert len(de["chapter_notes"]) == len(en["chapter_notes"]) == 5
    assert set(de["chapter_notes"]) == set(en["chapter_notes"])
    german, english, mechanics = [{e["comment"]: e for e in doc["events"]} for doc in (de,en,base)]
    assert len(german)==len(english)==len(mechanics)==150
    assert german.keys()==english.keys()==mechanics.keys()
    header = (ROOT / "src/catalog.h").read_text(encoding="utf-8")
    rows = TASK.findall(header)
    assert len(rows)==150
    # Rendering order matters: scripted IDs need not follow the player's route.
    external=json.loads((ROOT.parent / "moral_hints.json").read_text(encoding="utf-8"))
    assert external == de
    assert [json.loads(row[1]) for row in rows] == [e["comment"] for e in de["events"]] == [e["comment"] for e in en["events"]]
    assert set(de["sources"]) == set(en["sources"])
    seen=set()
    for ch, ident, points, count, text_de, text_en, confidence in rows:
        ident, text_de, text_en, confidence = map(json.loads,(ident,text_de,text_en,confidence))
        assert ident not in seen; seen.add(ident)
        assert mechanics[ident]["points"]==int(points) and mechanics[ident]["instances"]==int(count)
        assert german[ident]["confidence"]==english[ident]["confidence"]==confidence
        assert german[ident]["sources"]==english[ident]["sources"]
        assert german[ident]["hint"]==text_de and english[ident]["hint"]==text_en
        assert text_en.strip() and text_en.isascii() and text_en!=text_de
    assert seen==german.keys()
    notes=NOTE.findall(header)
    assert len(notes)==5
    note_by_text={v:k for k,v in de["chapter_notes"].items()}
    note_seen=set()
    for ch, d, e in notes:
        d,e=map(json.loads,(d,e))
        key=note_by_text[d]; assert key not in note_seen; note_seen.add(key)
        assert en["chapter_notes"][key]==e and e.strip() and e.isascii() and e!=d
    assert note_seen==set(de["chapter_notes"])
    print("Localization verified: 150 event hints, 5 chapter notes, identical IDs, values, instances and confidence.")


if __name__=="__main__":
    check()
