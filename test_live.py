import unittest
from live_tracker import summarize,signature,change_summary,threshold_text,ENDING_THRESHOLD

class LiveTests(unittest.TestCase):
    def test_signed_sum_and_other_entries(self):
        rows=[{'points':1,'comment':'karma_a'},{'points':-2,'comment':'karma_b'},{'points':1,'comment':'karma_a'},{'points':999,'comment':'not_karma'}]
        s=summarize(rows);self.assertEqual((s['karma_sum'],s['positive'],s['negative'],s['other_count'],s['all_sum']),(0,2,2,1,999))
    def test_ending_boundaries(self):
        self.assertEqual(ENDING_THRESHOLD,110)
        for total, reached, missing, reserve in ((-5,False,115,0),(0,False,110,0),(109,False,1,0),(110,True,0,0),(111,True,0,1),(137,True,0,27)):
            with self.subTest(total=total):
                s=summarize([{'points':total,'comment':'karma_test'}])
                self.assertEqual((s['ending_total'],s['threshold_reached'],s['points_missing'],s['points_reserve']),(total,reached,missing,reserve))
                self.assertIn('Schwelle erreicht' if reached else 'bis zur Schwelle',threshold_text(s))
    def test_signed_and_unlabeled_ending_entries(self):
        rows=[{'points':112,'comment':'karma_a'},{'points':-3,'comment':'karma_b'},{'points':1,'comment':''}]
        s=summarize(rows)
        self.assertEqual((s['karma_sum'],s['ending_total'],s['all_positive'],s['all_negative']),(109,110,113,3))
        self.assertTrue(s['threshold_reached'])
        rows.append({'points':-1,'comment':'other'})
        s=summarize(rows)
        self.assertEqual(s['ending_total'],109)
        self.assertFalse(s['threshold_reached'])
    def test_endgame_totals(self):
        s=summarize([{'points':138,'comment':'karma_test'},{'points':-1,'comment':'karma_test2'}])
        self.assertEqual((s['ending_total'],s['all_positive'],s['all_negative'],s['points_reserve']),(137,138,1,27))
    def test_empty_list(self):
        s=summarize([])
        self.assertEqual((s['ending_total'],s['points_missing'],s['threshold_reached']),(0,110,False))
    def test_duplicates_and_rollback(self):
        a=(1,'karma_a');b=(-1,'karma_b');c=(1,'karma_c')
        r=change_summary((a,a,b),(a,c))
        self.assertEqual(len(r['removed']),2);self.assertEqual(r['added'],[{'points':1,'comment':'karma_c'}])
    def test_actual_report(self):
        # Synthetic transcription of the observed P04 sequence, not a game dump.
        rows=[{'points':1,'comment':f'karma_{i}'} for i in range(7)]
        self.assertEqual(summarize(rows)['karma_sum'],7);rows.append({'points':1,'comment':'karma_l00_2_ann_talk'});self.assertEqual(summarize(rows)['karma_sum'],8)

if __name__=='__main__':unittest.main()
