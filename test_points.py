import struct
import unittest
from points_probe import resolve_accessor, read_points, capture, GLOBAL_RVA, MANAGER_OFFSET, GETTER_SLOT, POINTS_OFFSET

class FakeMemory:
    def __init__(self):self.data={}
    def set(self,a,b):self.data.update({a+i:v for i,v in enumerate(b)})
    def ptr(self,a,b):self.set(a,struct.pack('<Q',b))
    def read(self,a,n):
        if any(a+i not in self.data for i in range(n)):return None
        return bytes(self.data[a+i] for i in range(n))
    def ensure_alive(self):pass

class PointTests(unittest.TestCase):
    def test_points_and_chain(self):
        mem=FakeMemory(); base=0x10000000; root=0x20000000; mgr=0x20010000; vt=0x20020000; getter=base+0x2000; player=0x20030000; array=0x20050000; comment=0x20060000
        mem.ptr(base+GLOBAL_RVA,root);mem.ptr(root+MANAGER_OFFSET,mgr);mem.ptr(mgr,vt);mem.ptr(vt+GETTER_SLOT,getter)
        code=b'\x48\x8b\x81'+struct.pack('<i',0x390)+b'\xc3'
        mem.set(getter,code+b'\xcc'*(128-len(code)));mem.ptr(mgr+0x390,player);mem.ptr(player,vt)
        mem.set(player+POINTS_OFFSET,struct.pack('<QHH',array,8,2));mem.set(array,struct.pack('<iIQiIQ',2,0,comment,-1,0,0))
        mem.set(comment+0x0c,struct.pack('<H',4));mem.set(comment+0x14,b'test')
        r=capture(mem,base,0x1000,0x10000,'test')
        self.assertIsNone(r['accessor_problem']);self.assertTrue(r['points_data']['valid']);self.assertEqual(r['points_data']['sum'],1);self.assertEqual(r['points_data']['records'][0]['comment'],'test')
    def test_unknown_accessor_does_not_guess(self):
        mem=FakeMemory();mem.set(0x100000,b'\x55\x48\x89\xe5'+b'\xcc'*12)
        p,_,e=resolve_accessor(mem,0x100000,0x200000,0x100000,0x110000);self.assertIsNone(p);self.assertIsNotNone(e)
    def test_invalid_bounds_and_missing_record(self):
        mem=FakeMemory();player=0x100000;mem.set(player+POINTS_OFFSET,struct.pack('<QHH',0x200000,1,3));self.assertFalse(read_points(mem,player)['valid'])
        mem.set(player+POINTS_OFFSET,struct.pack('<QHH',0x200000,3,1));self.assertFalse(read_points(mem,player)['valid'])
    def test_negative_disp_and_thunk(self):
        mem=FakeMemory();mem.set(0x100000,b'\xe9'+struct.pack('<i',0x20-5)+b'\xcc'*11);mem.set(0x100020,b'\x48\x8b\x41\xf8\xc3'+b'\xcc'*24);mem.ptr(0x200000-8,0x300000)
        p,_,e=resolve_accessor(mem,0x100000,0x200000,0x100000,0x110000);self.assertEqual(p,0x300000);self.assertIsNone(e)

if __name__=='__main__':unittest.main()
