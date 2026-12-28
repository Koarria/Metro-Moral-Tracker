import unittest
from spoiler_layout import layout_options,split_rows,clamped_position
from spoiler_panel import SpoilerVisibility, format_task
from moral_tasks import chapter_tasks
from chapters import CHAPTERS

class FullSpoilerTests(unittest.TestCase):
    def test_auto_open_after_first_recognized_chapter(self):
        v=SpoilerVisibility(True)
        self.assertFalse(v.update(False,None))
        self.assertTrue(v.update(True,'l00_1'))
        self.assertFalse(v.toggle())
        # New records in current chapter don't override a user's choice.
        self.assertFalse(v.update(True,'l00_1'))
        # A genuinely different chapter always opens again.
        self.assertTrue(v.update(True,'l00_2'))
        self.assertTrue(v.update(True,'l00_1'))
    def test_unknown_level_and_rollback_do_not_show_stale_hints(self):
        v=SpoilerVisibility(True)
        v.update(True,'l00_1')
        self.assertFalse(v.update(True,'not_a_chapter'))
        self.assertIsNone(v.chapter)
        self.assertTrue(v.update(True,'l00_1'))
        v.toggle()
        self.assertFalse(v.update(False,None))
        self.assertFalse(v.update(True,'l00_1'))
    def test_most_tasks_prefers_columns(self):
        self.assertEqual(next(layout_options(13,1400)),(2,440,10))
        self.assertEqual(next(layout_options(5,1400)),(1,440,10))
        for cols,w,size in layout_options(13,810):
            self.assertLessEqual(cols*w+(cols-1)*8+30,810)
            self.assertGreaterEqual(size,8)
    def test_all_rows_present_and_in_order(self):
        for chapter in CHAPTERS:
            rows=chapter_tasks([],chapter)
            for cols in range(1,min(3,len(rows))+1):
                groups=split_rows(rows,cols)
                self.assertEqual([x for group in groups for x in group],rows)
                sizes=[len(g) for g in groups]
                self.assertLessEqual(max(sizes)-min(sizes),1)
    def test_non_destructive_format_and_uncertainty(self):
        for chapter in CHAPTERS:
            for r in chapter_tasks([],chapter):
                header,hint,unsure=format_task(r)
                self.assertEqual(hint,r['hint'])
                self.assertIn(f'{r["points"]*r["instances"]:+d}',header)
                self.assertEqual(bool(unsure),r['confidence']!='guide')
                if unsure:self.assertIn(r['comment'].removeprefix('karma_'),unsure)
                if r['points']<0:self.assertIn('Vermeiden',header)
    def test_window_keeps_inside_actual_monitor(self):
        self.assertEqual(clamped_position((1650,900,2650,1500),(0,0,1920,1040)),(920,440))
        self.assertEqual(clamped_position((-300,50,400,600),(-1920,0,0,1040)),(-700,50))
        self.assertEqual(clamped_position((40,40,890,790),(0,0,1920,1040)),(40,40))

if __name__=='__main__':unittest.main()
