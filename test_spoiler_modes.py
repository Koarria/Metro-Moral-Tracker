import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch, Mock
from spoiler_panel import SpoilerVisibility,SpoilerPanel

class ModeTests(unittest.TestCase):
    def test_hidden_default_show_only_current_chapter(self):
        v=SpoilerVisibility(False)
        self.assertFalse(v.update(True,'l00_1'))
        self.assertTrue(v.toggle())
        self.assertTrue(v.update(True,'l00_1'))
        self.assertFalse(v.update(True,'l00_2'))
        self.assertFalse(v.update(True,'l00_1'))
    def test_visible_default_hide_only_current_chapter(self):
        v=SpoilerVisibility(True)
        self.assertTrue(v.update(True,'l00_1'))
        self.assertFalse(v.toggle())
        self.assertFalse(v.update(True,'l00_1'))
        self.assertTrue(v.update(True,'l00_2'))
    def test_loading_same_chapter_keeps_manual_override(self):
        for default in (True,False):
            v=SpoilerVisibility(default)
            v.update(True,'l00_1')
            v.toggle()
            self.assertFalse(v.update(False,None))
            self.assertEqual(v.update(True,'l00_1'),not default)
            self.assertEqual(v.update(True,'l00_2'),default)
    def test_changing_mode_immediately_resets_override(self):
        v=SpoilerVisibility(True)
        v.update(True,'l00_1')
        self.assertFalse(v.set_default(False))
        self.assertTrue(v.toggle())
        self.assertTrue(v.set_default(False))  # same mode preserves override
        self.assertTrue(v.set_default(True))
        self.assertFalse(v.toggle())
        self.assertFalse(v.set_default(False))
        self.assertFalse(v.update(True,'l00_2'))
    def test_mode_change_before_game_is_loaded(self):
        v=SpoilerVisibility()
        self.assertFalse(v.set_default(False))
        self.assertFalse(v.update(True,'l00_1'))
        self.assertTrue(v.set_default(True))
    def test_default_is_hidden_and_new_session_resets(self):
        v=SpoilerVisibility()
        self.assertFalse(v.show_by_default)
        self.assertFalse(v.update(True,'l00_1'))
        self.assertTrue(v.set_default(True))
        self.assertTrue(v.update(True,'l00_2'))
        fresh=SpoilerVisibility()
        self.assertFalse(fresh.show_by_default)
        self.assertFalse(fresh.update(True,'l00_2'))
    def test_mode_change_only_mutates_memory(self):
        panel=SpoilerPanel.__new__(SpoilerPanel)
        panel.visibility=SpoilerVisibility()
        panel.visibility.update(True,'l00_1')
        panel.mode_choice=Mock()
        panel.show=Mock();panel._hide_display=Mock()
        with patch('builtins.open',side_effect=AssertionError('unexpected file access')), \
             patch.object(Path,'open',side_effect=AssertionError('unexpected file access')):
            panel.set_default_mode(True)
            self.assertTrue(panel.visibility.visible)
            panel.toggle()
            self.assertFalse(panel.visibility.visible)
            self.assertTrue(panel.visibility.show_by_default)
            panel.set_default_mode(False)
            self.assertFalse(panel.visibility.show_by_default)
    def test_previous_setting_file_ignored_and_unchanged(self):
        with TemporaryDirectory() as d:
            p=Path(d)/'Metro_Moral_Tracker'/'spoiler.json'
            p.parent.mkdir()
            previous=b'{"show_by_default": true}'
            p.write_bytes(previous)
            with patch.dict(os.environ,{'LOCALAPPDATA':d}):
                v=SpoilerVisibility()
                self.assertFalse(v.show_by_default)
                v.update(True,'l00_1')
                v.set_default(True)
                self.assertTrue(v.visible)
                self.assertEqual(p.read_bytes(),previous)
                self.assertEqual(list(p.parent.iterdir()),[p])

if __name__=='__main__':unittest.main()
