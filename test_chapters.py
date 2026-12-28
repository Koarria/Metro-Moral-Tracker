import unittest
from collections import Counter
from chapters import CHAPTERS,CATALOG,TOTAL_POSITIVE,chapter_id,chapter_rows,forecast

class ChapterTests(unittest.TestCase):
    def test_catalog(self):
        self.assertEqual(len(CHAPTERS),30)
        self.assertEqual(len(CATALOG),150)
        self.assertEqual(sum(CATALOG.values()),151)
        self.assertEqual(TOTAL_POSITIVE,202)
        self.assertEqual(sum(p*n for (c,p),n in CATALOG.items() if p<0),-108)
        self.assertEqual(CATALOG['karma_l09_beggar_ammo',1],2)
    def test_chapter_mapping(self):
        self.assertEqual(chapter_id('karma_l00_1_balalaika_use'),'l00_1')
        self.assertEqual(chapter_id('karma_l10_1_explorer'),'l10_1')
        self.assertEqual(chapter_id('karma_l10_2_explorer'),'l10_2')
        self.assertEqual(chapter_id('karma_l09_1_test'),'l09')
        self.assertEqual(chapter_id('karma_l39_ethereal_good_boy'),'l39')
        self.assertEqual(chapter_id('unknown'),'other')
    def test_empty_new_game(self):
        f=forecast([],'l00_1')
        self.assertEqual((f['status'],f['remaining_upper'],f['final_upper'],f['required_percent']),('possible',202,202,55))
        self.assertEqual(len(chapter_rows([])),30)
    def test_duplicates_and_negative(self):
        rows=[{'points':1,'comment':'karma_l09_beggar_ammo'}]*2+[{'points':-2,'comment':'karma_l09_fisherman_steal'}]
        out=next(r for r in chapter_rows(rows,'l09') if r['chapter_id']=='l09')
        self.assertEqual((out['positive'],out['negative'],out['net'],out['maximum'],out['remaining_upper']),(2,2,0,14,12))
        self.assertEqual(forecast(rows,'l09')['unmatched_events'],0)
        self.assertEqual(forecast(rows+[rows[0]],'l09')['status'],'unknown')
    def test_passed_chapter_no_more_points(self):
        rows=[{'points':1,'comment':'karma_l00_1_guitar_use'}]
        f=forecast(rows,'l00_2')
        self.assertEqual((f['total'],f['remaining_upper'],f['final_upper'],f['past_positive_percent']),(1,197,198,20))
        self.assertEqual(chapter_rows(rows,'l00_2')[0]['remaining_upper'],0)
    def test_wrong_chapter_unknown(self):
        rows=[{'points':5,'comment':'karma_l19_moskvin_reveal'}]
        self.assertEqual(forecast(rows,'l00_1')['status'],'unknown')
        self.assertEqual(forecast(rows,None)['status'],'unknown')
        self.assertEqual(forecast([{'points':1,'comment':'other'}],'l00_1')['status'],'unknown')
    def test_insufficient_endgame(self):
        f=forecast([],'l20')
        self.assertEqual((f['remaining_upper'],f['final_upper'],f['status']),(1,1,'insufficient'))
    def test_all_known_positive(self):
        records=[{'points':p,'comment':c} for (c,p),n in CATALOG.items() if p>0 for _ in range(n)]
        f=forecast(records,'l20')
        self.assertEqual((f['total'],f['remaining_upper'],f['status'],f['reserve']),(202,0,'reached',92))
    def test_threshold_boundaries(self):
        # Build realistic catalog subsets whose total is exactly 109 / 110.
        # Use a deterministic subset-sum to cover exact boundary.
        choices=[(c,p) for (c,p),n in CATALOG.items() if p>0 and chapter_id(c)!='l20' for _ in range(n)]
        dp={0:[]}
        for c,p in choices:
            for t,old in list(dp.items()):
                if t+p<=110 and t+p not in dp:dp[t+p]=old+[{'points':p,'comment':c}]
        f=forecast(dp[109],'l20')
        self.assertEqual((f['status'],f['required_percent'],f['final_upper']),('possible',100,110))
        f=forecast(dp[110],'l20')
        self.assertEqual((f['status'],f['reserve'],f['required_percent']),('reached',0,0))
        f=forecast(dp[109]+[{'points':-1,'comment':'karma_l20_wounded_kill'}],'l20')
        self.assertEqual(f['status'],'insufficient')

if __name__=='__main__':unittest.main()
