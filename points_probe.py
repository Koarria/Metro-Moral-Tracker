"""Read-only validation of the supported game's point records."""
from __future__ import annotations
import datetime as dt
import struct

GLOBAL_RVA=0xFBD820
MANAGER_OFFSET=0x38
GETTER_SLOT=0x6E0
POINTS_OFFSET=0x1818
MAX_ENTRIES=4096
MAX_COMMENT=4096


def pointer_ok(n):
    return isinstance(n,int) and 0x10000 <= n < 0x0000800000000000


def read_ptr(mem, address):
    if not pointer_ok(address):
        return None
    b=mem.read(address,8)
    return struct.unpack('<Q',b)[0] if b is not None and len(b)==8 else None


def hexaddr(n):
    return f'0x{n:016X}' if n is not None else None


def resolve_accessor(mem, start, obj, text_lo, text_hi):
    """Recognize a small set of straight-line accessor shapes; never execute game code.

    Return only if all instructions before an actual RET have been recognized.
    Any other form is a diagnostic-only result.
    """
    pc=start
    rax=None
    rcx=obj
    trace=[]
    seen=set()
    for _ in range(16):
        if pc in seen or not text_lo <= pc < text_hi:
            return None,trace,'unknown or repeated code address'
        seen.add(pc)
        n=min(16,text_hi-pc)
        b=mem.read(pc,n)
        if b is None:
            return None,trace,'unreadable code'
        if b[:1]==b'\xc3':
            trace.append({'address':hexaddr(pc),'operation':'ret'})
            return rax,trace,None
        # Optional compiler-generated jump thunk.
        if b[:1] == b'\xe9' and len(b)>=5:
            target=pc+5+struct.unpack_from('<i',b,1)[0]
            trace.append({'address':hexaddr(pc),'operation':'jmp','target':hexaddr(target)})
            pc=target
            continue
        if b[:1] == b'\xeb' and len(b)>=2:
            target=pc+2+struct.unpack_from('<b',b,1)[0]
            trace.append({'address':hexaddr(pc),'operation':'jmp','target':hexaddr(target)})
            pc=target
            continue
        if b[:3] in (b'\x48\x8b\xc1',b'\x48\x89\xc8'):
            rax=rcx; length=3; op='mov rax,rcx'
        elif b[:2] in (b'\x33\xc0',b'\x31\xc0'):
            rax=0; length=2; op='zero eax'
        elif b[:2] in (b'\x48\x8b', b'\x48\x8d') and len(b)>=3 and b[2] in (0x01,0x41,0x81,0x00,0x40,0x80):
            # mov/lea rax,[rcx or rax + disp]; no general emulator.
            mod=b[2]; src=rcx if (mod&7)==1 else rax
            if not pointer_ok(src):
                return None,trace,'invalid accessor base'
            if mod & 0xC0 == 0x40 and len(b)>=4:
                disp=struct.unpack_from('<b',b,3)[0]; length=4
            elif mod & 0xC0 == 0x80 and len(b)>=7:
                disp=struct.unpack_from('<i',b,3)[0]; length=7
            elif mod & 0xC0 == 0:
                disp=0; length=3
            else:
                return None,trace,'unknown displacement'
            location=src+disp
            if not pointer_ok(location):
                return None,trace,'invalid accessor location'
            rax=read_ptr(mem,location) if b[1]==0x8B else location
            op=f'{"mov" if b[1]==0x8B else "lea"} rax,[{"rcx" if (mod&7)==1 else "rax"}{disp:+#x}]'
            if rax is None:
                return None,trace,'unreadable pointer'
        elif b[:3] in (b'\x48\x83\xc1',b'\x48\x83\xe9') and len(b)>=4:
            d=struct.unpack_from('<b',b,3)[0]
            rcx=rcx+d if b[2]==0xc1 else rcx-d
            length=4; op='adjust rcx'
        elif b[:3] in (b'\x48\x81\xc1',b'\x48\x81\xe9') and len(b)>=7:
            d=struct.unpack_from('<i',b,3)[0]
            rcx=rcx+d if b[2]==0xc1 else rcx-d
            length=7; op='adjust rcx'
        elif b[:1]==b'\x90':
            length=1; op='nop'
        elif b[:4]==b'\xf3\x0f\x1e\xfa':
            length=4; op='endbr64'
        else:
            trace.append({'address':hexaddr(pc),'unknown_bytes':b.hex()})
            return None,trace,'accessor not recognized; requires analysis'
        trace.append({'address':hexaddr(pc),'operation':op,'rax':hexaddr(rax),'rcx':hexaddr(rcx)})
        pc+=length
    return None,trace,'instruction limit'


def read_comment(mem, ptr):
    if ptr==0:
        return ''
    if not pointer_ok(ptr):
        return None
    raw=mem.read(ptr+0xc,2)
    if raw is None:
        return None
    n=struct.unpack('<H',raw)[0]
    if n > MAX_COMMENT:
        return None
    if n==0:
        return ''
    b=mem.read(ptr+0x14,n)
    if b is None:
        return None
    # The binary registers a stringz field. Keep undecodable strings marked.
    return b.rstrip(b'\x00').decode('utf-8',errors='replace')


def read_points(mem, player):
    if not pointer_ok(player):
        return {'valid':False,'reason':'no player candidate'}
    h=mem.read(player+POINTS_OFFSET,12)
    if h is None:
        return {'valid':False,'reason':'points header not readable'}
    ptr,cap,count=struct.unpack('<QHH',h)
    result={'pointer':hexaddr(ptr),'capacity':cap,'count':count,'valid':False}
    if count>cap or cap>MAX_ENTRIES or count>MAX_ENTRIES:
        return dict(result,reason='unexpected vector bounds')
    if (count or cap) and not pointer_ok(ptr):
        return dict(result,reason='invalid vector pointer')
    if count==0:
        if mem.read(player+POINTS_OFFSET,12)!=h:
            return dict(result,reason='vector changed during read')
        return dict(result,valid=True,records=[],sum=0,warning='empty vector; not confirmed')
    raw=mem.read(ptr,count*16)
    if raw is None:
        return dict(result,reason='records unreadable')
    records=[]
    for i in range(count):
        n=struct.unpack_from('<i',raw,16*i)[0]
        string_ptr=struct.unpack_from('<Q',raw,16*i+8)[0]
        comment=read_comment(mem,string_ptr)
        records.append({'index':i,'points':n,'comment':comment,'comment_pointer':hexaddr(string_ptr)})
    # Reject a sample if the header or records changed while reading comments.
    if mem.read(player+POINTS_OFFSET,12)!=h or mem.read(ptr,count*16)!=raw:
        return dict(result,reason='vector changed during read')
    # Structure verification is deliberately conservative, not proof of meaning.
    if any(abs(r['points'])>100000 or r['comment'] is None for r in records):
        return dict(result,reason='implausible points or unreadable strings',records=records)
    return dict(result,valid=True,records=records,sum=sum(r['points'] for r in records))


def capture(mem, base, text_rva, text_size, label):
    mem.ensure_alive()
    root=read_ptr(mem,base+GLOBAL_RVA)
    manager=read_ptr(mem,root+MANAGER_OFFSET) if pointer_ok(root) else None
    vtable=read_ptr(mem,manager) if pointer_ok(manager) else None
    getter=read_ptr(mem,vtable+GETTER_SLOT) if pointer_ok(vtable) else None
    text_lo,text_hi=base+text_rva,base+text_rva+text_size
    result={'time':dt.datetime.now().astimezone().isoformat(),'label':label,
            'root':hexaddr(root),'manager':hexaddr(manager),'vtable':hexaddr(vtable),
            'getter_address':hexaddr(getter),'getter_rva':getter-base if pointer_ok(getter) else None}
    if pointer_ok(getter) and text_lo <= getter < text_hi:
        b=mem.read(getter,min(128,text_hi-getter))
        result['getter_bytes_hex']=b.hex() if b else None
        player,trace,problem=resolve_accessor(mem,getter,manager,text_lo,text_hi)
        result.update({'accessor_trace':trace,'accessor_problem':problem,'player_candidate':hexaddr(player)})
        if pointer_ok(player):
            result['player_vtable_candidate']=hexaddr(read_ptr(mem,player))
            result['points_data']=read_points(mem,player)
    else:
        result['accessor_problem']='getter outside verified module code or not readable'
    mem.ensure_alive()
    return result
