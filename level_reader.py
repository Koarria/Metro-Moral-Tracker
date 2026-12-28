"""Read the current campaign map from the verified Redux engine object."""
from dataclasses import dataclass
import re
import struct
from points_probe import GLOBAL_RVA, read_ptr, pointer_ok
from chapters import CHAPTERS

LEVEL_OFFSET=0x130
STRING_LENGTH=0x0C
STRING_DATA=0x14
# From the user's P12 runtime code report, same SHA256 as the current
# supported executable. Each sequence independently accesses the same
# pointer GLOBAL_RVA (0xFBD820) and field +0x130. Some pages/functions are
# not available in their decoded form immediately after attaching.
CODE_SIGNATURES={
    # P13's two original references (wrong_level / D6 path)
    0x676199: bytes.fromhex('48 8b 05 80 76 94 00 48 8b 98 30 01 00 00'),
    0x20839F: bytes.fromhex('48 8b 05 7a 54 db 00 48 8b b0 30 01 00 00'),
    # Additional runtime-confirmed sequences (auto_save, change_map, wrong_level)
    0x519F9: bytes.fromhex('48 8b 05 20 be f6 00 48 85 c9 4c 8d 41 14 48 8b 90 30 01 00 00'),
    0x53E27: bytes.fromhex('48 8b 05 f2 99 f6 00 48 8b 80 30 01 00 00'),
    0x53EF1: bytes.fromhex('48 8b 05 28 99 f6 00 48 8b 88 30 01 00 00'),
    0x54258: bytes.fromhex('48 8b 0d c1 95 f6 00 4c 8b c8 48 8b 99 30 01 00 00'),
    0x74357A: bytes.fromhex('48 8b 05 9f a2 87 00 48 8b 98 30 01 00 00'),
}
MAP_PATHS={'2034/'+name: key for name,key in (
    ('l00_intro_1','l00_1'),('l00_intro_2','l00_2'),('l01_jail','l01'),
    ('l02_escape','l02'),('l03_camp_1','l03_1'),('l03_camp_2','l03_2'),
    ('l04_catacombs','l04_1'),('l04_plane','l04_2'),('l05_theatre','l05'),
    ('l06_revolution_intro','l06_1'),('l06_revolution_main','l06_2'),
    ('l07_tunnel','l07_1'),('l07_tunnel_2','l07_2'),('l08_water_tunnel','l08'),
    ('l09_venice','l09'),('l10_swamp','l10_1'),('l10_swamp_02','l10_2'),
    ('l11_undercity','l11'),('l12_circus','l12_1'),('l12_circus_2','l12_2'),
    ('l13_train_1','l13_1'),('l13_train_2','l13_2'),('l14_bridge','l14_1'),
    ('l14_bridge_2','l14_2'),('l15_train_depot','l15'),('l16_dead_city','l16'),
    ('l17_red_square','l17'),('l18_garden','l18'),('l19_polis','l19'),
    ('l20_d6_defense','l20'),
)}
assert len(MAP_PATHS)==len(CHAPTERS)==30 and set(MAP_PATHS.values())==set(CHAPTERS)

@dataclass(frozen=True)
class LevelReading:
    path: str|None=None
    chapter_id: str|None=None
    reason: str|None=None
    root: int|None=None
    pointer: int|None=None
    def info(self):
        return {'path':self.path,'chapter_id':self.chapter_id,'reason':self.reason}

def verify_level_code(mem,base):
    # The caller already checked the complete EXE SHA256. One exact
    # instruction sequence is enough to confirm the same layout; the map
    # pointer and bounded path must still pass all read_level checks.
    return any(mem.read(base+rva,len(code))==code for rva,code in CODE_SIGNATURES.items())

class LevelCodeGate:
    """Latch a proven layout only for this process; retry until proven.

    A failure at startup is not permanent, and on attach the worker creates
    a new gate. No unverified layout is used for automatic chapter selection.
    """
    def __init__(self):
        self.verified=False
    def check(self,mem,base):
        if not self.verified:self.verified=verify_level_code(mem,base)
        return self.verified

def decode_path(raw):
    try:
        # Some engine strings may include the terminator in the length.
        s=raw.rstrip(b'\0').decode('ascii').lower().replace('\\','/')
    except UnicodeDecodeError:
        return None
    return s if re.fullmatch(r'[a-z0-9_./-]{1,256}',s) else None

def read_string(mem,ptr):
    b=mem.read(ptr+STRING_LENGTH,2)
    if not b or len(b)!=2:return None
    n=struct.unpack('<H',b)[0]
    if not 1<=n<=256:return None
    raw=mem.read(ptr+STRING_DATA,n)
    return raw if raw is not None and len(raw)==n else None

def read_level(mem,base,code_verified=True):
    """None means a changing or inconsistent read; unknown stable maps carry a reason."""
    if not code_verified:
        return LevelReading(reason='Level-Code noch nicht bestätigt (erneute Prüfung)')
    root=read_ptr(mem,base+GLOBAL_RVA)
    if not pointer_ok(root):
        return LevelReading(reason='Kein lesbares Levelobjekt',root=root)
    ptr=read_ptr(mem,root+LEVEL_OFFSET)
    if not pointer_ok(ptr):
        return LevelReading(reason='Kein geladenes Level',root=root,pointer=ptr)
    raw=read_string(mem,ptr)
    if (read_ptr(mem,base+GLOBAL_RVA)!=root or
            read_ptr(mem,root+LEVEL_OFFSET)!=ptr or read_string(mem,ptr)!=raw):
        return None
    path=decode_path(raw) if raw is not None else None
    key=MAP_PATHS.get(path)
    reason=None if key else ('Karte nicht im Hauptspielkatalog' if path else 'Levelkennung nicht lesbar')
    return LevelReading(path,key,reason,root,ptr)
