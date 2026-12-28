import os
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from build_exe import verify_pe, pyinstaller_args, ROOT, TARGETS, OVERLAY_NAME
from pe_helpers import pids
from live_tracker import App

class ReleaseTests(unittest.TestCase):
    def test_no_report_method(self):
        self.assertFalse(hasattr(App,'open_reports'))
    def test_hidden_process_list(self):
        with patch.object(subprocess,'CREATE_NO_WINDOW',0x08000000,create=True):
            with patch('pe_helpers.subprocess.check_output',return_value='"metro.exe","1234","Console","1","1 K"\n') as call:
                self.assertEqual(pids(),[1234])
                self.assertEqual(call.call_args.kwargs['creationflags'],0x08000000)
                self.assertEqual(call.call_args.kwargs['timeout'],10)
                self.assertEqual(call.call_args.kwargs['stdin'],subprocess.DEVNULL)
    def test_process_list_error(self):
        with patch('pe_helpers.subprocess.check_output',side_effect=subprocess.CalledProcessError(1,'tasklist')):
            with self.assertRaises(RuntimeError):pids()
    def test_pyinstaller_data_and_entry_are_absolute(self):
        with TemporaryDirectory() as d:
            base=Path(d)/'python'
            base.mkdir()
            stage=Path(d)/'build'
            stage.mkdir()
            args=pyinstaller_args(Path(d)/'python.exe',stage,base)
            data=args[args.index('--add-data')+1]
            self.assertEqual(data,str(ROOT/'chapter_catalog.json')+':.')
            source=Path(data.rsplit(':',1)[0])
            self.assertTrue(source.is_absolute() and source.is_file())
            entry=Path(args[-1])
            self.assertTrue(entry.is_absolute() and entry.is_file())
            self.assertEqual(entry,ROOT/'live_tracker.py')
            self.assertNotEqual(source.parent,stage)
    def test_overlay_build_is_independent_and_includes_web_assets(self):
        with TemporaryDirectory() as d:
            base=stage=Path(d)
            normal,overlay=TARGETS
            args=pyinstaller_args(base/'python.exe',stage,base,name=overlay[0],entry=overlay[1],extra_data=overlay[2])
            self.assertEqual(OVERLAY_NAME,'Metro_Moral_Tracker_Browser_Overlay')
            self.assertEqual(args[args.index('--name')+1],OVERLAY_NAME)
            self.assertEqual(Path(args[-1]),ROOT/'steam_overlay.py')
            for name in ('chapter_catalog.json','moral_hints.json','overlay.html','overlay.css','overlay.js','webcam.html','webcam.css','webcam.js'):
                self.assertIn(str(ROOT/name)+':.',args)
            normal_args=pyinstaller_args(base/'python.exe',stage,base)
            for name in overlay[2]:
                self.assertNotIn(str(ROOT/name)+':.',normal_args)
            self.assertEqual(Path(normal_args[-1]),ROOT/'live_tracker.py')
    def test_pe_validation(self):
        with TemporaryDirectory() as d:
            p=Path(d)/'app.exe'
            b=bytearray(256);b[:2]=b'MZ';struct.pack_into('<I',b,0x3c,0x80)
            b[0x80:0x84]=b'PE\x00\x00';struct.pack_into('<H',b,0x84,0x8664)
            struct.pack_into('<H',b,0x98,0x20b);struct.pack_into('<H',b,0x98+68,2)
            p.write_bytes(b);verify_pe(p)
            struct.pack_into('<H',b,0x98+68,3);p.write_bytes(b)
            with self.assertRaises(ValueError):verify_pe(p)
            struct.pack_into('<H',b,0x84,0x14c);p.write_bytes(b)
            with self.assertRaises(ValueError):verify_pe(p)

if __name__=='__main__':unittest.main()
