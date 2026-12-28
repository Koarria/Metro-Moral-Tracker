import struct
import unittest
from level_reader import (CODE_SIGNATURES, MAP_PATHS, LEVEL_OFFSET, STRING_DATA,
                          STRING_LENGTH, LevelReading, LevelCodeGate, read_level, verify_level_code,
                          decode_path)
from points_probe import GLOBAL_RVA
from chapters import CHAPTERS
from live_tracker import App
from test_level_probe import Var, Label

class Memory:
    def __init__(self):self.bytes={}
    def write(self,addr,raw):
        for i,b in enumerate(raw):self.bytes[addr+i]=b
    def ptr(self,addr,p):self.write(addr,struct.pack('<Q',p))
    def read(self,addr,n):
        try:return bytes(self.bytes[addr+i] for i in range(n))
        except KeyError:return None

BASE=0x7ff6304d0000
ROOT=0x1a52d0fb410
PTR=0x1a51dcb7a30

def memory(path,ptr=PTR,terminator=False):
    m=Memory();m.ptr(BASE+GLOBAL_RVA,ROOT);m.ptr(ROOT+LEVEL_OFFSET,ptr)
    raw=path.encode('ascii')+(b'\0' if terminator else b'')
    m.write(ptr+STRING_LENGTH,struct.pack('<H',len(raw)));m.write(ptr+STRING_DATA,raw)
    for rva,code in CODE_SIGNATURES.items():m.write(BASE+rva,code)
    return m

class TestLevelReader(unittest.TestCase):
    def test_d6_chain(self):
        m=memory(r'2034\l20_d6_defense')
        self.assertTrue(verify_level_code(m,BASE))
        self.assertEqual(read_level(m,BASE),LevelReading('2034/l20_d6_defense','l20',None,ROOT,PTR))
    def test_complete_known_paths(self):
        self.assertEqual(set(MAP_PATHS.values()),set(CHAPTERS))
        self.assertEqual(len(MAP_PATHS),30)
        for path,chapter in MAP_PATHS.items():
            with self.subTest(path=path):
                self.assertEqual(read_level(memory(path.upper(),terminator=True),BASE).chapter_id,chapter)
    def test_unknown_paths_not_guessed(self):
        for p in ('2034/l06_revolution','2034/l00_door_open','dlc/l20_d6_defense','2034/l20_d6_defense_extra'):
            info=read_level(memory(p),BASE)
            self.assertIsNone(info.chapter_id);self.assertEqual(info.path,p)
    def test_invalid_length_and_null(self):
        m=memory('2034/l20_d6_defense')
        m.write(PTR+STRING_LENGTH,struct.pack('<H',65535))
        self.assertIsNone(read_level(m,BASE).chapter_id)
        m.ptr(ROOT+LEVEL_OFFSET,0)
        self.assertIsNone(read_level(m,BASE).chapter_id)
        m.ptr(BASE+GLOBAL_RVA,0)
        self.assertIsNone(read_level(m,BASE).chapter_id)
    def test_wrong_code_falls_back(self):
        m=memory('2034/l20_d6_defense')
        for rva in CODE_SIGNATURES:m.write(BASE+rva,b'\x90')
        self.assertFalse(verify_level_code(m,BASE))
        self.assertIsNone(read_level(m,BASE,False).chapter_id)
    def test_additional_verified_reference_suffices(self):
        self.assertEqual(len(CODE_SIGNATURES),7)
        for chosen,code in CODE_SIGNATURES.items():
            m=memory('2034/l18_garden')
            for rva in CODE_SIGNATURES:m.write(BASE+rva,b'\x90')
            m.write(BASE+chosen,code)
            self.assertTrue(verify_level_code(m,BASE))
            self.assertEqual(read_level(m,BASE,True).chapter_id,'l18')
    def test_gate_retries_and_latches_only_for_one_attach(self):
        m=memory('2034/l18_garden')
        for rva in CODE_SIGNATURES:m.write(BASE+rva,b'\x90')
        gate=LevelCodeGate()
        self.assertFalse(gate.check(m,BASE))
        chosen=0x53E27
        m.write(BASE+chosen,CODE_SIGNATURES[chosen])
        self.assertTrue(gate.check(m,BASE))
        m.write(BASE+chosen,b'\x90')
        self.assertTrue(gate.check(m,BASE))
        self.assertFalse(LevelCodeGate().check(m,BASE))
    def test_every_reference_addresses_same_fields(self):
        for rva,code in CODE_SIGNATURES.items():
            self.assertEqual(rva+7+struct.unpack_from('<i',code,3)[0],GLOBAL_RVA)
            self.assertTrue(code.endswith(struct.pack('<I',LEVEL_OFFSET)))

    def test_pointer_changes_rejected(self):
        m=memory('2034/l20_d6_defense')
        orig=m.read
        def changing(addr,n):
            val=orig(addr,n)
            if addr==PTR+STRING_DATA:m.ptr(ROOT+LEVEL_OFFSET,PTR+0x1000)
            return val
        m.read=changing
        self.assertIsNone(read_level(m,BASE))
    def test_string_changes_rejected(self):
        m=memory('2034/l20_d6_defense')
        orig=m.read
        def changing(addr,n):
            val=orig(addr,n)
            if addr==PTR+STRING_DATA:m.write(addr,b'X')
            return val
        m.read=changing
        self.assertIsNone(read_level(m,BASE))
    def test_invalid_string(self):
        for raw in (b'2034/l00_intro_1\0bad',b'\xff',b' 2034/l20_d6_defense',b''):
            self.assertIsNone(decode_path(raw))
    def test_gui_switch_without_point_award(self):
        a=App.__new__(App);a.chapter_window=None;a.current_chapter=None
        a.available=True;a.auto_mode=Var(True);a.current_rows=[]
        a.chapter_choice=Var();a.chapter_counts=Var();a.forecast_text=Var()
        a.forecast_numbers=Var();a.forecast_label=Label()
        a.last_level=read_level(memory('2034/l00_intro_1'),BASE).info()
        a.apply_level();a.fill_chapters()
        self.assertEqual(a.chapter_choice.get(),'Sparta')
        self.assertIn('+0 / 5',a.chapter_counts.get())
        a.last_level=read_level(memory('2034/l00_intro_2'),BASE).info()
        a.apply_level();a.fill_chapters()
        self.assertEqual(a.chapter_choice.get(),'Ashes / Asche')
        self.assertIn('+0 / 4',a.chapter_counts.get())
        a.next_chapter()
        self.assertEqual(a.current_chapter,'l00_2')
        a.last_level=LevelReading(reason='Keine Karte').info()
        a.apply_level();a.fill_chapters()
        self.assertEqual(a.chapter_choice.get(),'Nicht erkannt')
        self.assertEqual(a.chapter_counts.get(),'—')
        self.assertIn('Keine Karte',a.forecast_text.get())
        a.auto_mode.set(False);a.chapter_choice.set('Sparta');a.select_chapter()
        self.assertEqual(a.current_chapter,'l00_1')

if __name__=='__main__':unittest.main()
