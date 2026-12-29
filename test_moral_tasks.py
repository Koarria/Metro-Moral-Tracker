from collections import Counter
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock
from chapters import CATALOG, CHAPTERS, chapter_rows
from moral_tasks import TASKS, CHAPTER_NOTES, HINT_PATH, load_hints, chapter_tasks, chapter_task_summary
from spoiler_panel import SpoilerPanel, SpoilerVisibility, format_task
from build_exe import pyinstaller_args, ROOT

def record(comment,p):
    return {'comment':comment,'points':p}

class TaskTests(unittest.TestCase):
    def test_every_event_and_chapter_covered(self):
        self.assertEqual(len(TASKS),150)
        self.assertEqual({(r['comment'],r['points']):r['instances'] for r in TASKS},CATALOG)
        self.assertEqual({r['chapter'] for r in TASKS},set(CHAPTERS))
        self.assertEqual(sum(r['instances'] for r in TASKS),151)
        self.assertEqual(sum(r['points']*r['instances'] for r in TASKS if r['points']>0),202)
        self.assertEqual(sum(r['points']*r['instances'] for r in TASKS if r['points']<0),-108)
    def test_current_chapter_only_and_open(self):
        a=chapter_tasks([record('karma_l00_2_ann_talk',1)],'l00_1')
        self.assertEqual(len(a),5)
        self.assertTrue(all(r['status']=='open' and r['chapter']=='l00_1' for r in a))
        self.assertFalse(any('Leichen' in r['hint'] for r in a))
        self.assertEqual(chapter_tasks([],None),[])
        self.assertEqual(chapter_tasks([], 'dlc'),[])
    def test_exact_id_and_signed_value_match(self):
        a=chapter_tasks([record('karma_l00_1_guitar_use',1),
                         record('karma_l00_1_balalaika_use',9)],'l00_1')
        rows={r['comment']:r for r in a}
        self.assertEqual(rows['karma_l00_1_guitar_use']['status'],'done')
        self.assertEqual(rows['karma_l00_1_balalaika_use']['status'],'open')
        self.assertEqual(chapter_task_summary(a)['positive_done'],1)
    def test_duplicate_partial_and_done(self):
        r=record('karma_l09_beggar_ammo',1)
        for count,status in ((0,'open'),(1,'partial'),(2,'done'),(3,'done')):
            rows=chapter_tasks([r]*count,'l09')
            beggar=next(x for x in rows if x['comment']==r['comment'])
            self.assertEqual((beggar['status'],beggar['earned'],beggar['actual']),(status,min(count,2),count))
            self.assertEqual(chapter_task_summary(rows)['overflow'],max(0,count-2))
    def test_negative_not_automatically_completed(self):
        pos=record('karma_l03_1_captive_spare',3);neg=record('karma_l03_1_captive_kill',-6)
        for recs,positive,negative in (([],'open','avoid'),([pos],'done','avoid'),([neg],'open','penalty')):
            rows=chapter_tasks(recs,'l03_1')
            self.assertEqual([x['status'] for x in rows],[positive,negative])
    def test_rollback_recalculates(self):
        r=record('karma_l00_1_guitar_use',1)
        self.assertEqual(chapter_task_summary(chapter_tasks([r],'l00_1'))['positive_done'],1)
        self.assertEqual(chapter_task_summary(chapter_tasks([],'l00_1'))['positive_done'],0)
    def test_summary_matches_p13_all_catalog(self):
        records=[record(c,p) for (c,p),n in CATALOG.items() for _ in range(n)]
        old={r['chapter_id']:r for r in chapter_rows(records)}
        for key in CHAPTERS:
            s=chapter_task_summary(chapter_tasks(records,key))
            self.assertEqual(s['positive_points'],old[key]['positive'])
            self.assertEqual(s['positive_max'],old[key]['maximum'])
            self.assertEqual(s['positive_done'],s['positive_total'])
            self.assertEqual(s['negative_done'],s['negative_total'])
    def test_uncertain_entries_are_explicit(self):
        uncertainty=Counter(r['confidence'] for r in TASKS)
        self.assertTrue(uncertainty['approx']>0 and uncertainty['id']>0)
        self.assertIn('l06_2',CHAPTER_NOTES)
        d6=chapter_tasks([], 'l20')
        self.assertTrue(all(r['confidence']=='id' for r in d6))
    def test_revolution_route_and_exact_progress_after_reordering(self):
        prefix = 'karma_l06_2_'
        order = ['talk_1','talk_2','talk_5','talk_6','talk_3','talk_4','secrets_visit','civilian_kill']
        rows = chapter_tasks([record(prefix+'talk_5',1),record(prefix+'civilian_kill',-10)],'l06_2')
        self.assertEqual([r['comment'] for r in rows],[prefix+c for c in order])
        self.assertEqual([r['status'] for r in rows],
                         ['open','open','done','open','open','open','open','penalty'])
        self.assertEqual([r['points'] for r in rows], [1]*7+[-10])
        self.assertEqual([r['confidence'] for r in rows],
                         ['guide']*4+['approx']*3+['guide'])
        self.assertEqual(chapter_task_summary(rows)['positive_max'],7)
        self.assertEqual(chapter_task_summary(rows)['positive_points'],1)
        self.assertEqual(chapter_task_summary(rows)['negative_done'],1)
        self.assertEqual(json.loads(HINT_PATH.read_text(encoding='utf-8')),
                         json.loads((HINT_PATH.parent/'ingame/moral_hints.json').read_text(encoding='utf-8')))

    def test_facility_live_confirmed_mappings_and_route(self):
        prefix = 'karma_l03_2_'
        order = ['talk_2','talk_3','loot_no_kill','talk_1','victim_spare','victim_kill',
                 'farm_no_kill','vents_sewers','talk_4','balcony_no_kill','hydro_no_kill',
                 'officer_spare','officer_kill']
        confirmed = {'talk_2': (1,'misshandelt'), 'talk_3': (1,'Spind'),
                     'loot_no_kill': (3,'Pistole'), 'talk_1': (1,'Elektriker'),
                     'farm_no_kill': (2,'Wandloch'), 'talk_4': (1,'Hinrichtung')}
        for ident,(points,word) in confirmed.items():
            rows = chapter_tasks([record(prefix+ident,points)],'l03_2')
            self.assertEqual([r['comment'] for r in rows],[prefix+c for c in order])
            done=[r for r in rows if r['status']=='done']
            self.assertEqual(len(done),1)
            self.assertEqual(done[0]['comment'],prefix+ident)
            self.assertIn(word,done[0]['hint'])
            self.assertEqual(done[0]['confidence'],'guide')
            self.assertIn('F',done[0]['sources'])
            self.assertEqual(done[0]['points'],points)
        all_rows={r['comment']:r for r in chapter_tasks([],'l03_2')}
        for k in ('balcony_no_kill','hydro_no_kill'):
            self.assertEqual(all_rows[prefix+k]['confidence'],'approx')
        for k in ('officer_spare','officer_kill'):
            self.assertEqual(all_rows[prefix+k]['confidence'],'id')

    def test_reject_incomplete_or_duplicate_hint_file(self):
        data=json.loads(HINT_PATH.read_text(encoding='utf-8'))
        with TemporaryDirectory() as d:
            p=Path(d)/'hints.json'
            for events in (data['events'][:-1], data['events']+[data['events'][0]]):
                p.write_text(json.dumps({**data,'events':events}),encoding='utf-8')
                with self.assertRaises(ValueError):load_hints(p)
    def test_spoiler_auto_open_and_auto_update(self):
        v=SpoilerVisibility(True)
        self.assertFalse(v.visible)
        self.assertTrue(v.update(True,'l00_1'))
        self.assertFalse(v.toggle())
        self.assertFalse(v.update(True,'l00_1'))
        self.assertTrue(v.update(True,'l00_2'))
        self.assertFalse(v.update(False,'l00_2'))
        self.assertIsNone(v.chapter)
        self.assertTrue(v.update(True,'l00_2'))
        self.assertFalse(v.toggle())
        self.assertFalse(v.update(False,None))
        self.assertFalse(v.update(True,'l00_2'))
        self.assertTrue(v.update(True,'l00_1'))
    def test_spoiler_no_redundant_intro(self):
        tasks=chapter_tasks([record('karma_l00_1_guitar_use',1)],'l00_1')
        text='\n'.join(x for r in tasks for x in format_task(r))
        self.assertNotIn('Nur dieses Kapitel',text)
        self.assertIn('Gitarre',text)
        self.assertIn('✓ Verbucht',text)
    def test_both_json_files_are_in_onefile_build(self):
        with TemporaryDirectory() as d:
            args=pyinstaller_args(Path(d)/'python.exe',Path(d),Path(d))
            datas=[args[i+1] for i,a in enumerate(args) if a=='--add-data']
            self.assertIn(str(ROOT/'chapter_catalog.json')+':.',datas)
            self.assertIn(str(ROOT/'moral_hints.json')+':.',datas)
            for d in datas:self.assertTrue(Path(d.rsplit(':',1)[0]).is_file())

if __name__=='__main__':unittest.main()
