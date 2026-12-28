"""Screen-aware layout candidates and window placement for the no-scroll view."""
from __future__ import annotations
import ctypes as C
from ctypes import wintypes as W
import sys

def layout_options(count,available_width):
    """Preference: readable text and 1–2 columns; denser layouts only as needed."""
    # Panel padding (20), outer margin (10), and inter-column gap (8).
    usable=max(1,available_width-30)
    preferred=(2,1,3) if count>=7 else (1,2,3)
    seen=set()
    for size in (10,9,8):
        for columns in preferred:
            if columns>count:continue
            max_col=(usable-(columns-1)*8)//columns
            minimum={10:335,9:295,8:240}[size]
            if max_col<minimum:continue
            for desired in (440,560,660):
                w=min(desired,max_col)
                option=(columns,w,size)
                if option not in seen:
                    seen.add(option)
                    yield option
    # Physically tiny monitors still receive a complete (never truncated) list.
    if not seen:yield (1,max(200,usable),8)

def split_rows(rows,columns):
    """Keep guide order, read each column from top to bottom."""
    q,r=divmod(len(rows),columns)
    out=[];start=0
    for i in range(columns):
        size=q+(i<r)
        out.append(rows[start:start+size]);start+=size
    return out

def _win_window_info(root):
    u=C.WinDLL('user32',use_last_error=True)
    ptr=C.c_void_p
    class MONITORINFO(C.Structure):
        _fields_=[('cbSize',W.DWORD),('rcMonitor',W.RECT),('rcWork',W.RECT),('dwFlags',W.DWORD)]
    def bind(name,ret,*args):
        f=getattr(u,name);f.restype=ret;f.argtypes=args;return f
    ancestor=bind('GetAncestor',W.HWND,W.HWND,W.UINT)
    monitor=bind('MonitorFromWindow',ptr,W.HWND,W.DWORD)
    monitor_info=bind('GetMonitorInfoW',W.BOOL,ptr,C.POINTER(MONITORINFO))
    get_rect=bind('GetWindowRect',W.BOOL,W.HWND,C.POINTER(W.RECT))
    set_pos=bind('SetWindowPos',W.BOOL,W.HWND,W.HWND,C.c_int,C.c_int,C.c_int,C.c_int,W.UINT)
    hwnd=ancestor(root.winfo_id(),2) or root.winfo_id()
    m=monitor(hwnd,2)
    mi=MONITORINFO();mi.cbSize=C.sizeof(mi)
    rc=W.RECT()
    if not m or not monitor_info(m,C.byref(mi)) or not get_rect(hwnd,C.byref(rc)):
        return None
    work=mi.rcWork
    return (hwnd,(work.left,work.top,work.right,work.bottom),(rc.left,rc.top,rc.right,rc.bottom),set_pos)

def work_area(root):
    if sys.platform=='win32':
        try:
            info=_win_window_info(root)
            if info:return info[1]
        except (OSError,ValueError):pass
    return (0,0,root.winfo_screenwidth(),max(1,root.winfo_screenheight()-55))

def clamped_position(rect,area):
    l,t,r,b=rect;al,at,ar,ab=area
    x=max(al,min(l,ar-(r-l)))
    y=max(at,min(t,ab-(b-t)))
    return (x,y)

def keep_window_on_screen(root,selected_area=None):
    """Move only when necessary; no change to focus, z-order or monitor."""
    if sys.platform!='win32' or root.state()!='normal':return
    try:
        info=_win_window_info(root)
        if not info:return
        hwnd,area,rect,set_pos=info
        x,y=clamped_position(rect,selected_area or area)
        if (x,y)!=rect[:2]:
            # SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE
            set_pos(hwnd,None,x,y,0,0,0x0001|0x0004|0x0010)
    except (OSError,ValueError):pass
