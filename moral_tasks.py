"""Read-only per-chapter moral task hints and exact live progress."""
from __future__ import annotations
from collections import Counter
import json
from pathlib import Path
from chapters import CATALOG, CHAPTERS, chapter_id
from pe_helpers import EXPECTED_SHA

HINT_PATH=Path(__file__).with_name('moral_hints.json')

def load_hints(path=HINT_PATH):
    data=json.loads(path.read_text(encoding='utf-8'))
    if data['schema']!=1 or data['exe_sha256']!=EXPECTED_SHA:
        raise ValueError('Moral-Aufgaben: falscher Spiel-Build.')
    by_comment={c:(p,n) for (c,p),n in CATALOG.items()}
    if len(by_comment)!=len(CATALOG):
        raise ValueError('Moral-Aufgaben: Katalog besitzt mehrdeutige IDs.')
    seen=set()
    ordered=[]
    for event in data['events']:
        c=event['comment']
        if c in seen or c not in by_comment:
            raise ValueError('Moral-Aufgaben: doppelte oder unbekannte ID.')
        if event['confidence'] not in ('guide','approx','id') or not event['hint'].strip():
            raise ValueError('Moral-Aufgaben: ungültige Beschreibung.')
        if not event['sources'] or any(s not in data['sources'] for s in event['sources']):
            raise ValueError('Moral-Aufgaben: Quellen fehlen.')
        seen.add(c)
        p,n=by_comment[c]
        ordered.append({**event,'points':p,'instances':n,'chapter':chapter_id(c)})
    if seen!=set(by_comment):
        raise ValueError('Moral-Aufgaben: Katalog unvollständig.')
    if any(key not in CHAPTERS for key in data.get('chapter_notes',{})):
        raise ValueError('Moral-Aufgaben: unbekanntes Kapitel.')
    return ordered,data.get('chapter_notes',{}),data['sources']

TASKS, CHAPTER_NOTES, SOURCES=load_hints()

def chapter_tasks(records,current):
    """The actual point list is authoritative, never a guess from total karma."""
    if current not in CHAPTERS:return []
    awarded=Counter((r.get('comment'),r['points']) for r in records)
    rows=[]
    for event in TASKS:
        if event['chapter']!=current:continue
        p,n=event['points'],event['instances']
        actual=awarded[event['comment'],p]
        count=min(n,actual)
        if p>0:
            status='done' if count==n else 'partial' if count else 'open'
        else:
            status='penalty' if count else 'avoid'
        rows.append({**event,'earned':count,'actual':actual,'status':status})
    return rows

def chapter_task_summary(rows):
    plus=[r for r in rows if r['points']>0]
    minus=[r for r in rows if r['points']<0]
    return {
        'positive_done':sum(r['earned'] for r in plus),
        'positive_total':sum(r['instances'] for r in plus),
        'positive_points':sum(r['points']*r['earned'] for r in plus),
        'positive_max':sum(r['points']*r['instances'] for r in plus),
        'negative_done':sum(r['earned'] for r in minus),
        'negative_total':sum(r['instances'] for r in minus),
        'overflow':sum(max(0,r['actual']-r['instances']) for r in rows),
    }
