"""Campaign catalog and optimistic reachability, grounded in the P10 scan."""
from __future__ import annotations
from collections import Counter, defaultdict
from pathlib import Path
import json
import re
from pe_helpers import EXPECTED_SHA

CHAPTERS_EN = {
    'l00_1':'Sparta', 'l00_2':'Ashes', 'l01':'Pavel', 'l02':'Reich',
    'l03_1':'Separation', 'l03_2':'Facility', 'l04_1':'Torchlight', 'l04_2':'Echoes',
    'l05':'Bolshoi', 'l06_1':'Korbut', 'l06_2':'Revolution',
    'l07_1':'Regina', 'l07_2':'Bandits', 'l08':'Dark Water', 'l09':'Venice',
    'l10_1':'Sundown', 'l10_2':'Nightfall', 'l11':'Undercity',
    'l12_1':'Contagion', 'l12_2':'Quarantine',
    'l13_1':'Khan', 'l13_2':'The Chase', 'l14_1':'The Crossing',
    'l14_2':'Bridge', 'l15':'Depot', 'l16':'The Dead City',
    'l17':'Red Square', 'l18':'The Garden', 'l19':'Polis', 'l20':'D6',
}
# Deutsche Namen nach deutschsprachigen Redux-Kapitelübersichten.
# Bei gleichlautenden Namen keine unnötige Verdoppelung.
CHAPTERS_DE = {
    'l00_1':'Sparta', 'l00_2':'Asche', 'l01':'Pawel', 'l02':'Reich',
    'l03_1':'Trennung', 'l03_2':'Einrichtung', 'l04_1':'Fackellicht', 'l04_2':'Echos',
    'l05':'Bolschoi', 'l06_1':'Korbut', 'l06_2':'Revolution',
    'l07_1':'Regina', 'l07_2':'Banditen', 'l08':'Finstere Gewässer', 'l09':'Venedig',
    'l10_1':'Sonnenuntergang', 'l10_2':'Nachteinbruch', 'l11':'Unterstadt',
    'l12_1':'Infektion', 'l12_2':'Quarantäne', 'l13_1':'Khan',
    'l13_2':'Die Verfolgung', 'l14_1':'Die Kreuzung', 'l14_2':'Brücke',
    'l15':'Depot', 'l16':'Die tote Stadt', 'l17':'Roter Platz',
    'l18':'Der Garten', 'l19':'Polis', 'l20':'D6',
}
CHAPTERS = {k: en if en==CHAPTERS_DE[k] else en+' / '+CHAPTERS_DE[k] for k,en in CHAPTERS_EN.items()}
SPLIT = {'l00','l03','l04','l06','l07','l10','l12','l13','l14'}
ORDER = {k:i for i,k in enumerate(CHAPTERS)}
PREFIX = re.compile(r'^karma_(l[0-9]{2})(?:_(\d+))?_',re.I)
THRESHOLD=110
CATALOG_PATH=Path(__file__).with_name('chapter_catalog.json')

def chapter_id(comment):
    if not isinstance(comment,str):return 'other'
    m=PREFIX.match(comment)
    if not m:return 'other'
    base=m.group(1).lower()
    if base in SPLIT:
        sub=base+'_'+str(m.group(2))
        return sub if sub in CHAPTERS else base+'_unassigned'
    return base

def load_catalog(path=CATALOG_PATH):
    data=json.loads(path.read_text(encoding='utf-8'))
    if data['schema']!=1 or data['exe_sha256']!=EXPECTED_SHA or data['scope']!='main_campaign':
        raise ValueError('Kapitelkatalog nicht für diesen Spiel-Build.')
    counts={}
    for e in data['events']:
        c,p,n=e['comment'],e['points'],e['instances']
        if chapter_id(c) not in CHAPTERS or type(p) is not int or type(n) is not int or not 1<=n<=2 or p==0 or (c,p) in counts:
            raise ValueError('Ungültiger Kapitelkatalog.')
        counts[c,p]=n
    if (len(counts),sum(counts.values()),sum(p*n for (c,p),n in counts.items() if p>0),sum(p*n for (c,p),n in counts.items() if p<0))!=(150,151,202,-108):
        raise ValueError('Kapitelkatalog: Prüfsummen stimmen nicht.')
    if set(chapter_id(c) for c,p in counts)!=set(CHAPTERS):
        raise ValueError('Kapitelkatalog unvollständig.')
    return counts

CATALOG=load_catalog()
TOTAL_POSITIVE=sum(p*n for (c,p),n in CATALOG.items() if p>0)

def chapter_rows(records,current=None,include_all=True):
    groups=defaultdict(list)
    awarded=Counter((r.get('comment'),r['points']) for r in records)
    for r in records:groups[chapter_id(r.get('comment'))].append(r['points'])
    maximum=Counter()
    unused=Counter()
    for (c,p),n in CATALOG.items():
        key=chapter_id(c)
        if p>0:
            maximum[key]+=p*n
            unused[key]+=p*max(0,n-awarded.get((c,p),0))
    keys=set(groups)|set(CHAPTERS) if include_all else set(groups)
    result=[]
    for key in sorted(keys,key=lambda k:(ORDER.get(k,999),k)):
        vals=groups[key]
        positive=sum(v for v in vals if v>0)
        negative=sum(-v for v in vals if v<0)
        known=key in CHAPTERS
        phase=(('past' if ORDER[key]<ORDER[current] else 'current' if key==current else 'future')
               if known and current in ORDER else None)
        left=(0 if phase=='past' else unused[key]) if phase is not None else None
        result.append({'chapter_id':key,'chapter':CHAPTERS.get(key,'Nicht zugeordnet' if key=='other' else key),
                       'positive':positive,'negative':negative,'net':positive-negative,
                       'events':len(vals),'maximum':maximum[key] if known else None,
                       'unused_catalog_positive':unused[key] if known else None,
                       'remaining_upper':left,'phase':phase})
    return result

def forecast(records,current=None):
    total=sum(r['points'] for r in records)
    missing=max(0,THRESHOLD-total)
    awarded=Counter((r.get('comment'),r['points']) for r in records)
    unmatched=sum(max(0,n-CATALOG.get(pair,0)) for pair,n in awarded.items())
    latest=max((ORDER[chapter_id(c)] for c,p in awarded if chapter_id(c) in ORDER),default=-1)
    result={'total':total,'missing':missing,'reserve':max(0,total-THRESHOLD),
            'current':current,'unmatched_events':unmatched,'status':'unknown',
            'remaining_upper':None,'final_upper':None,'required_percent':None,'past_positive_percent':None}
    if unmatched:
        result['reason']='Spielstand enthält nicht im Hauptspielkatalog erfasste Ereignisse.'
        return result
    if current not in ORDER:
        result['reason']='Bitte das aktuelle Kapitel auswählen.'
        return result
    if ORDER[current]<latest:
        result['reason']='Auswahl liegt vor bereits gespeicherten Kapitelereignissen.'
        return result
    rows=chapter_rows(records,current)
    remaining=sum(r['remaining_upper'] for r in rows if r['remaining_upper'] is not None)
    past=[r for r in rows if r['phase']=='past']
    past_max=sum(r['maximum'] for r in past)
    past_plus=sum(r['positive'] for r in past)
    result.update(remaining_upper=remaining,final_upper=total+remaining,
                  required_percent=0 if missing==0 else (missing*100+remaining-1)//remaining if remaining else None,
                  past_positive_percent=(past_plus*100//past_max if past_max else None),
                  status='reached' if missing==0 else 'possible' if total+remaining>=THRESHOLD else 'insufficient',
                  reason=None)
    return result
