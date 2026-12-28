import unittest
from chapters import CHAPTERS,CHAPTERS_EN,CHAPTERS_DE
from live_tracker import App

class Var:
    def __init__(self,value=''):self.value=value
    def set(self,value):self.value=value
    def get(self):return self.value

class Label:
    def config(self,**kw):self.kw=kw

class P12Tests(unittest.TestCase):
    def test_bilingual_names(self):
        self.assertEqual(len(CHAPTERS),30)
        self.assertEqual(set(CHAPTERS_EN),set(CHAPTERS_DE))
        self.assertEqual(CHAPTERS['l00_2'],'Ashes / Asche')
        self.assertEqual(CHAPTERS['l03_2'],'Facility / Einrichtung')
        self.assertEqual(CHAPTERS['l09'],'Venice / Venedig')
        self.assertEqual(CHAPTERS['l20'],'D6')
        self.assertEqual(len(set(CHAPTERS.values())),30)
    def test_inline_ui_without_chapter_window(self):
        a=App.__new__(App)
        a.chapter_window=None;a.current_chapter=None;a.available=True;a.auto_mode=Var(False)
        a.current_rows=[{'points':1,'comment':'karma_l00_1_guitar_use'}]
        a.chapter_choice=Var('Sparta');a.chapter_counts=Var();a.forecast_text=Var();a.forecast_numbers=Var();a.forecast_label=Label()
        a.select_chapter()
        self.assertIn('+1 / 5',a.chapter_counts.get())
        self.assertIn('Rest + bis 201',a.forecast_numbers.get())
        a.next_chapter()
        self.assertEqual(a.chapter_choice.get(),'Ashes / Asche')
        self.assertIn('+0 / 4',a.chapter_counts.get())
        self.assertIn('Rest + bis 197',a.forecast_numbers.get())
        a.reset_chapter();a.fill_chapters()
        self.assertEqual(a.chapter_choice.get(),'Bitte wählen')
        self.assertEqual(a.chapter_counts.get(),'—')

if __name__=='__main__':unittest.main()
