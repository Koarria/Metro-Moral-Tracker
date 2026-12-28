"""Read-only live moral point display for the verified Metro Last Light Redux build."""
from __future__ import annotations
from collections import Counter
import queue
import struct
import sys
import threading
import tkinter as tk
from tkinter import ttk

from win_read import WinMemory, sha256_file
from pe_helpers import EXPECTED_SHA, main_module, parse_pe, pids
from points_probe import capture, read_ptr, GLOBAL_RVA, MANAGER_OFFSET, GETTER_SLOT, pointer_ok

from chapters import CHAPTERS, ORDER, chapter_rows, forecast, TOTAL_POSITIVE
from level_reader import read_level, LevelCodeGate
from spoiler_panel import SpoilerPanel
from spoiler_layout import work_area, keep_window_on_screen
from ui_scale import UIScale, SCALE_PRESETS, DEFAULT_SCALE, scale_label

ENDING_THRESHOLD=110
POLL=0.5


def summarize(records):
    # P06/P07/P08: the D6 comparison uses every signed points_data entry,
    # regardless of its comment. Preserve P05's karma-only statistics separately.
    karma=[r for r in records if isinstance(r['comment'],str) and r['comment'].startswith('karma_')]
    total=sum(r['points'] for r in records)
    difference=total-ENDING_THRESHOLD
    return {'karma_sum':sum(r['points'] for r in karma),
            'positive':sum(r['points'] for r in karma if r['points']>0),
            'negative':sum(-r['points'] for r in karma if r['points']<0),
            'karma_count':len(karma),'all_count':len(records),
            'all_sum':total,
            'other_count':len(records)-len(karma),
            'all_positive':sum(r['points'] for r in records if r['points']>0),
            'all_negative':sum(-r['points'] for r in records if r['points']<0),
            'ending_threshold':ENDING_THRESHOLD,'ending_total':total,
            'threshold_reached':difference>=0,
            'points_missing':max(0,-difference),'points_reserve':max(0,difference)}


def threshold_text(s):
    if s['threshold_reached']:
        return f"Schwelle erreicht · {s['points_reserve']} Punkte Reserve"
    return f"Noch {s['points_missing']} Punkte bis zur Schwelle"


def signature(records):
    return tuple((r['points'],r['comment']) for r in records)


def change_summary(old,new):
    before,after=Counter(old),Counter(new)
    return {'added':[{'points':v,'comment':s} for v,s in (after-before).elements()],
            'removed':[{'points':v,'comment':s} for v,s in (before-after).elements()]}


def clean_records(records):
    return [{'points':r['points'],'comment':r['comment']} for r in records]


def stable_snapshot(mem,base,rva,size):
    snap=capture(mem,base,rva,size,'Live')
    p=snap.get('points_data',{})
    if not p.get('valid'):
        return None, p.get('reason') or snap.get('accessor_problem') or 'Punkteliste nicht lesbar'
    # Confirm the complete lookup chain still refers to the same player object.
    root=read_ptr(mem,base+GLOBAL_RVA)
    mgr=read_ptr(mem,root+MANAGER_OFFSET) if pointer_ok(root) else None
    vt=read_ptr(mem,mgr) if pointer_ok(mgr) else None
    g=read_ptr(mem,vt+GETTER_SLOT) if pointer_ok(vt) else None
    def as_int(key):
        value=snap.get(key)
        return int(value,16) if value is not None else None
    if (root,mgr,vt,g)!=(as_int('root'),as_int('manager'),as_int('vtable'),as_int('getter_address')):
        return None,'Spielerobjekt hat sich waehrend der Abfrage geaendert'
    return clean_records(p['records']), None


class SampleWorker(threading.Thread):
    def __init__(self,out,stop):
        super().__init__(daemon=True); self.out=out;self.stop=stop
    def send(self, **kw):
        self.out.put(kw)
    def run(self):
        mem=None
        last_error=None
        pending=None
        published_level=None
        try:
            while not self.stop.is_set():
                if mem is None:
                    candidate=None
                    try:
                        ids=pids()
                        if not ids:
                            raise RuntimeError('Warte auf Metro: Last Light Redux …')
                        if len(ids)!=1:
                            raise RuntimeError('Mehrere metro.exe-Prozesse erkannt')
                        candidate=WinMemory(ids[0]);candidate.ensure_alive()
                        if sha256_file(candidate.path)!=EXPECTED_SHA:
                            raise RuntimeError('Nicht unterstuetzte EXE-Version (Hash)')
                        base=main_module(candidate);rva,size,_=parse_pe(candidate.path)
                        level_gate=LevelCodeGate()
                        mem=candidate;candidate=None
                        pending=None;published_level=None
                        self.send(kind='attached',pid=mem.pid,base=f'0x{base:016X}')
                        last_error=None
                    except (OSError,ValueError,RuntimeError) as err:
                        msg=str(err)
                        if msg!=last_error:
                            self.send(kind='unavailable',message=msg);last_error=msg
                        if candidate is not None: candidate.close()
                        self.stop.wait(2.0);continue
                try:
                    code_verified=level_gate.check(mem,base)
                    level_before=read_level(mem,base,code_verified)
                    records,problem=stable_snapshot(mem,base,rva,size)
                    level_after=read_level(mem,base,code_verified)
                    if level_before is None or level_before!=level_after:
                        records=None;problem='Levelwechsel waehrend der Abfrage'
                    if records is None:
                        pending=None;published_level=None
                        if last_error!=problem:
                            self.send(kind='unavailable',message='Spielerdaten momentan nicht lesbar',detail=problem);last_error=problem
                    else:
                        sig=(signature(records),level_after)
                        # Never leave the old chapter displayed during a detected transition.
                        if published_level is not None and level_after!=published_level:
                            self.send(kind='unavailable',message='Levelwechsel – lese aktuellen Spielstand …')
                            published_level=None
                        # Require two identical sequential reads before publishing
                        # a changed state, especially an empty list during loading.
                        if sig==pending:
                            self.send(kind='sample',records=records,pid=mem.pid,level=level_after.info())
                            last_error=None;published_level=level_after
                        pending=sig
                except (OSError,ValueError,RuntimeError) as err:
                    self.send(kind='unavailable',message='Verbindung verloren; neuer Verbindungsversuch',detail=str(err))
                    mem.close();mem=None;pending=None
                self.stop.wait(POLL)
        finally:
            if mem is not None:mem.close()


class App:
    BG='#171b1c'; PANEL='#202729'; FG='#e9ece8'; MUTED='#a5afaa'; GREEN='#b1dc87'; RED='#ef9a92'; WARN='#f0c87a'
    def __init__(self,root,*,start_worker=True):
        self.root=root;self.q=queue.Queue();self.stop=threading.Event()
        self.ui=UIScale(root);ui=self.ui
        self.last_records=None;self.last_pid=None;self.last_score=None;self.available=False;self.expanded=False;self.chapter_window=None;self.chapter_tree=None;self.chapter_status=None;self.current_rows=[];self.current_chapter=None;self.chapter_combo=None;self.overview_next_btn=None;self.last_level=None
        root.title('Metro – Moral Tracker');root.configure(bg=self.BG);root.geometry('+40+40');root.minsize(450,1);root.resizable(False,False)
        root.attributes('-topmost',True);root.protocol('WM_DELETE_WINDOW',self.close)
        shell=ui.frame(root,bg=self.BG);ui.pack(shell, fill='both',expand=True)
        self.dashboard=ui.frame(shell,bg=self.BG);ui.pack(self.dashboard, side='left',fill='y',anchor='n')
        dashboard=self.dashboard
        self.score=tk.StringVar(value='—');self.ending=tk.StringVar(value='Hauptspiel: noch kein aktueller Wert');self.progress=tk.DoubleVar(value=0);self.breakdown=tk.StringVar(value='Warte auf Spiel …');self.status=tk.StringVar(value='Nicht verbunden');self.latest=tk.StringVar(value='');self.warning=tk.StringVar(value='');self.top=tk.BooleanVar(value=True);self.forecast_text=tk.StringVar(value='Kapitelprognose: warte auf Spiel');self.chapter_choice=tk.StringVar(value='Warte auf Level …');self.auto_mode=tk.BooleanVar(value=True);self.chapter_counts=tk.StringVar(value='—');self.forecast_numbers=tk.StringVar(value='')
        panel=ui.frame(dashboard,bg=self.PANEL,padx=16,pady=10);ui.pack(panel, fill='x',padx=10,pady=(10,6))
        ui.pack(ui.label(panel,text='MORALPUNKTE · HAUPTSPIEL',bg=self.PANEL,fg=self.MUTED,font=ui.font(10,'bold')), anchor='w')
        score_row=ui.frame(panel,bg=self.PANEL);ui.pack(score_row, fill='x')
        ui.pack(ui.label(score_row,textvariable=self.score,bg=self.PANEL,fg=self.GREEN,font=ui.font(34,'bold')), side='left')
        ui.pack(ui.label(score_row,text=f'/ {ENDING_THRESHOLD}',bg=self.PANEL,fg=self.MUTED,font=ui.font(18)), side='left',padx=(8,0),anchor='s',pady=8)
        ui.pack(ui.label(panel,textvariable=self.breakdown,bg=self.PANEL,fg=self.FG,font=ui.font(10)), anchor='w')
        ui.pack(ttk.Progressbar(panel,variable=self.progress,maximum=ENDING_THRESHOLD,mode='determinate'), fill='x',pady=(10,5))
        self.ending_label=ui.label(panel,textvariable=self.ending,bg=self.PANEL,fg=self.MUTED,font=ui.font(10,'bold'),wraplength=330,justify='left')
        ui.pack(self.ending_label, anchor='w')
        cp=ui.frame(dashboard,bg=self.PANEL,padx=12,pady=9);ui.pack(cp, fill='x',padx=10,pady=(0,6))
        head=ui.frame(cp,bg=self.PANEL);ui.pack(head, fill='x')
        ui.pack(ui.label(head,text='AKTUELLES KAPITEL',bg=self.PANEL,fg=self.MUTED,font=ui.font(9,'bold')), side='left')
        ui.pack(ttk.Checkbutton(head,text='Automatisch',variable=self.auto_mode,command=self.set_mode), side='right')
        cr=ui.frame(cp,bg=self.PANEL);ui.pack(cr, fill='x',pady=(4,4))
        self.main_chapter_combo=ttk.Combobox(cr,font='TkTextFont',values=tuple(CHAPTERS.values()),state='readonly',textvariable=self.chapter_choice,width=31)
        ui.pack(self.main_chapter_combo, side='left',fill='x',expand=True)
        self.main_chapter_combo.bind('<<ComboboxSelected>>',self.select_chapter)
        self.main_next_btn=ttk.Button(cr,text='Weiter →',command=self.next_chapter);ui.pack(self.main_next_btn, side='right',padx=(6,0))
        ui.pack(ui.label(cp,textvariable=self.chapter_counts,bg=self.PANEL,fg=self.FG,font=ui.font(13,'bold'),wraplength=404,justify='left'), anchor='w')
        self.forecast_label=ui.label(cp,textvariable=self.forecast_text,bg=self.PANEL,fg=self.MUTED,font=ui.font(10,'bold'),wraplength=404,justify='left')
        ui.pack(self.forecast_label, anchor='w',pady=(5,2))
        ui.pack(ui.label(cp,textvariable=self.forecast_numbers,bg=self.PANEL,fg=self.FG,font=ui.font(9),wraplength=404,justify='left'), anchor='w')
        ui.pack(ui.label(dashboard,textvariable=self.status,bg=self.BG,fg=self.MUTED,font=ui.font(9),wraplength=328,justify='left'), anchor='w',padx=14)
        ui.pack(ui.label(dashboard,textvariable=self.latest,bg=self.BG,fg=self.FG,font=ui.font(9),wraplength=328,justify='left'), anchor='w',padx=14)
        ui.pack(ui.label(dashboard,textvariable=self.warning,bg=self.BG,fg=self.WARN,font=ui.font(9),wraplength=328,justify='left'), anchor='w',padx=14)
        controls=ui.frame(dashboard,bg=self.BG);ui.pack(controls, fill='x',padx=10,pady=(4,4))
        self.details_btn=ttk.Button(controls,text='Ereignisse',command=self.toggle_details);ui.pack(self.details_btn, side='left')
        ui.pack(ttk.Button(controls,text='Kapitel',command=self.open_chapters), side='left',padx=(4,0))
        ui.pack(ttk.Checkbutton(controls,text='Immer oben',variable=self.top,command=lambda:root.attributes('-topmost',self.top.get())), side='left',padx=6)
        self.details=ui.frame(dashboard,bg=self.BG)
        self.tree=ttk.Treeview(self.details,columns=('p','event'),show='headings',height=10)
        self.tree.heading('p',text='Punkte');self.tree.heading('event',text='Ereignis-ID');self.tree.column('p',width=ui.px(55),anchor='e',stretch=False);self.tree.column('event',width=ui.px(265),anchor='w')
        scroll=ttk.Scrollbar(self.details,orient='vertical',command=self.tree.yview);self.tree.configure(yscrollcommand=scroll.set);ui.pack(self.tree, side='left',fill='both',expand=True);ui.pack(scroll, side='right',fill='y')
        self.tree.tag_configure('negative',foreground='#9b221e');self.tree.tag_configure('positive',foreground='#286c28')
        self.spoiler=SpoilerPanel(root,controls,host=shell,dashboard=dashboard,bg=self.BG,panel=self.PANEL,fg=self.FG,
                                muted=self.MUTED,green=self.GREEN,red=self.RED,warn=self.WARN,ui=ui)
        scale_row=ui.frame(dashboard,bg=self.BG)
        ui.pack(scale_row,fill='x',padx=10,pady=(0,8))
        ui.pack(ui.label(scale_row,text='Oberfläche:',bg=self.BG,fg=self.MUTED,font=ui.font(9)),side='left')
        self.scale_choice=tk.StringVar(value=scale_label(DEFAULT_SCALE))
        self.scale_combo=ttk.Combobox(scale_row,font='TkTextFont',state='readonly',values=tuple(SCALE_PRESETS),textvariable=self.scale_choice,width=15)
        ui.pack(self.scale_combo,side='right')
        self.scale_combo.bind('<<ComboboxSelected>>',self.change_ui_scale)
        self.set_mode()
        if start_worker:
            self.worker=SampleWorker(self.q,self.stop);self.worker.start();root.after(100,self.drain)
    def change_ui_scale(self,_event=None):
        # Wait until Tk's selection event has finished unposting the old
        # popdown before destroying/recreating its native Combobox.
        if _event is not None:
            self.root.after_idle(self.change_ui_scale)
            return
        percent=SCALE_PRESETS.get(self.scale_choice.get())
        if percent is not None:self.set_ui_scale(percent)

    def set_ui_scale(self,percent):
        self.scale_choice.set(scale_label(percent))
        if not self.ui.set(percent):return
        # A fresh entry avoids the stale font baseline/cropped text seen when
        # a Windows Combobox is resized while selected (200% -> 100%).
        self.main_chapter_combo=self.ui.recreate_combobox(self.main_chapter_combo,self.select_chapter)
        self.spoiler.mode_combo=self.ui.recreate_combobox(self.spoiler.mode_combo,self.spoiler._mode_changed)
        self.scale_combo=self.ui.recreate_combobox(self.scale_combo,self.change_ui_scale)
        if self.chapter_window is not None and self.chapter_window.winfo_exists():
            self.chapter_combo=self.ui.recreate_combobox(self.chapter_combo,self.select_chapter)
        p=self.ui.px
        self.root.minsize(p(450),1)
        self.tree.column('p',width=p(55))
        self.tree.column('event',width=p(265))
        if self.chapter_window is not None and self.chapter_window.winfo_exists():
            for column,width in zip(('chapter','positive','maximum','negative','net','remaining'),(300,60,65,58,60,72)):
                self.chapter_tree.column(column,width=p(width))
            self.resize_chapter_window(self.chapter_window)
        self.root.geometry('')
        self.root.update_idletasks()
        if self.spoiler.visible:self.spoiler.render()
        else:keep_window_on_screen(self.root)
        if self.chapter_window is not None and self.chapter_window.winfo_exists():
            keep_window_on_screen(self.chapter_window)

    def resize_chapter_window(self,w):
        p=self.ui.px
        left,top,right,bottom=self.spoiler.layout_bounds_override or work_area(self.root)
        width=max(1,min(p(760),right-left-p(24)))
        height=max(1,min(p(550),bottom-top-p(58)))
        w.minsize(min(p(660),width),min(p(400),height))
        w.geometry(f'{width}x{height}')

    def open_chapters(self):
        ui=self.ui
        if self.chapter_window is not None and self.chapter_window.winfo_exists():
            self.chapter_window.lift()
            return
        w=tk.Toplevel(self.root)
        self.chapter_window=w
        w.title('Moralpunkte nach Kapitel')
        w.configure(bg=self.BG)
        self.resize_chapter_window(w)
        w.transient(self.root)
        select=ui.frame(w,bg=self.BG);ui.pack(select, fill='x',padx=12,pady=(12,6))
        ui.pack(ui.label(select,text='Aktuelles Kapitel:',bg=self.BG,fg=self.FG), side='left')
        self.chapter_combo=ttk.Combobox(select,font='TkTextFont',values=tuple(CHAPTERS.values()),state='readonly',textvariable=self.chapter_choice,width=35)
        ui.pack(self.chapter_combo, side='left',padx=6)
        self.chapter_combo.bind('<<ComboboxSelected>>',self.select_chapter)
        self.overview_next_btn=ttk.Button(select,text='Weiter →',command=self.next_chapter);ui.pack(self.overview_next_btn, side='left')
        ui.pack(ttk.Checkbutton(select,text='Automatisch',variable=self.auto_mode,command=self.set_mode), side='left',padx=6)
        self.chapter_status=tk.StringVar()
        self.chapter_status_label=ui.label(w,textvariable=self.chapter_status,bg=self.BG,fg=self.FG,wraplength=720,justify='left',font=ui.font(10))
        ui.pack(self.chapter_status_label, anchor='w',padx=12,pady=(2,10))
        frame=ui.frame(w,bg=self.BG);ui.pack(frame, fill='both',expand=True,padx=12,pady=(0,8))
        columns=('chapter','positive','maximum','negative','net','remaining')
        self.chapter_tree=ttk.Treeview(frame,columns=columns,show='headings',height=16)
        for key,label,width in zip(columns,('Kapitel','Plus','Max. +','Minus','Netto','Rest +*'),(300,60,65,58,60,72)):
            self.chapter_tree.heading(key,text=label)
            self.chapter_tree.column(key,width=ui.px(width),anchor='w' if key=='chapter' else 'e',stretch=key=='chapter')
        self.chapter_tree.tag_configure('past',foreground='#777777')
        self.chapter_tree.tag_configure('current',background='#dbeacb',foreground='#202729')
        scroll=ttk.Scrollbar(frame,orient='vertical',command=self.chapter_tree.yview)
        self.chapter_tree.configure(yscrollcommand=scroll.set)
        ui.pack(self.chapter_tree, side='left',fill='both',expand=True);ui.pack(scroll, side='right',fill='y')
        ui.pack(ui.label(w,text='Max. + = Summe der positiven Skriptvergaben (202 insgesamt). Rest +* = optimistische Obergrenze; bereits verpasste Ereignisse im laufenden Kapitel und zukünftige Minuspunkte können sie verringern. Bei deaktivierter Automatik Kapitel bei jedem Wechsel aktualisieren.',bg=self.BG,fg=self.MUTED,wraplength=720,justify='left'), anchor='w',padx=12,pady=(0,10))
        w.protocol('WM_DELETE_WINDOW',self.close_chapters)
        self.set_mode()
    def close_chapters(self):
        if self.chapter_window is not None:self.chapter_window.destroy()
        self.chapter_window=self.chapter_tree=self.chapter_status=self.chapter_combo=self.overview_next_btn=None
    def apply_level(self):
        if not self.auto_mode.get():return
        key=(self.last_level or {}).get('chapter_id')
        self.current_chapter=key if key in CHAPTERS else None
        self.chapter_choice.set(CHAPTERS.get(self.current_chapter,'Nicht erkannt' if self.available else 'Warte auf Level …'))
    def set_mode(self):
        auto=self.auto_mode.get()
        for widget in (self.main_chapter_combo,self.chapter_combo):
            if widget is not None:widget.config(state='disabled' if auto else 'readonly')
        for widget in (self.main_next_btn,self.overview_next_btn):
            if widget is not None:widget.config(state='disabled' if auto else 'normal')
        if auto:self.apply_level()
        elif self.current_chapter not in CHAPTERS:self.chapter_choice.set('Bitte wählen')
        self.fill_chapters()
    def select_chapter(self,_event=None):
        if self.auto_mode.get():return
        value=self.chapter_choice.get()
        self.current_chapter=next((k for k,v in CHAPTERS.items() if v==value),None)
        self.fill_chapters()
    def next_chapter(self):
        if self.auto_mode.get():return
        if self.current_chapter not in ORDER:return
        keys=list(CHAPTERS)
        idx=ORDER[self.current_chapter]
        if idx+1<len(keys):
            self.current_chapter=keys[idx+1]
            self.chapter_choice.set(CHAPTERS[self.current_chapter])
            self.fill_chapters()
    def reset_chapter(self):
        self.current_chapter=None
        self.chapter_choice.set('Warte auf Level …' if self.auto_mode.get() else 'Bitte wählen')
    def sync_spoiler(self):
        if hasattr(self,'spoiler'):
            self.spoiler.update_context(self.available,self.current_chapter,self.current_rows,
                                        manual=not self.auto_mode.get())
    def fill_chapters(self):
        window_open=self.chapter_window is not None and self.chapter_window.winfo_exists()
        if window_open:
            tree=self.chapter_tree
            tree.delete(*tree.get_children())
        if not self.available:
            self.chapter_counts.set('—');self.forecast_numbers.set('');self.forecast_text.set('Kapitelprognose: kein aktueller Spielstand')
            self.forecast_label.config(fg=self.MUTED)
            if window_open:self.chapter_status.set('Kein aktueller Spielstand.')
            self.sync_spoiler()
            return
        f=forecast(self.current_rows,self.current_chapter)
        phase=f['status']
        current_row=next((r for r in chapter_rows(self.current_rows) if r['chapter_id']==self.current_chapter),None)
        if current_row is None or phase=='unknown':
            self.chapter_counts.set('—')
            self.forecast_numbers.set('')
        else:
            self.chapter_counts.set(f"+{current_row['positive']} / {current_row['maximum']} Plus · −{current_row['negative']} · Netto {current_row['net']:+d}")
            prior=f['past_positive_percent']
            prior_text='' if prior is None else f' · bisher {prior}% der Pluspunkte'
            self.forecast_numbers.set(f'Rest + bis {f["remaining_upper"]} · fehlen {f["missing"]} · Obergrenze {f["final_upper"]}'+prior_text)
        color={'unknown':self.MUTED,'reached':self.GREEN,'possible':self.WARN,'insufficient':self.RED}[phase]
        if phase=='unknown':
            reason=f['reason']
            if self.auto_mode.get() and self.current_chapter is None:
                reason=(self.last_level or {}).get('reason') or 'Level wird noch erkannt'
            short='Kapitelprognose: '+reason
            detail=reason+'\nOhne gültige Kapitelauswahl keine Restpunktprognose.'
            valid_current=None
        else:
            need=f['required_percent']
            if phase=='reached':
                short=f'Schwelle erreicht (+{f["reserve"]} Reserve)'
            elif phase=='possible':
                short=f'Theoretisch möglich · mind. {need}% der Restpunkte nötig'
            else:
                short='Restpunkte im Katalog reichen nicht aus'
            required='—' if need is None else f'{need}%'
            past='—' if f['past_positive_percent'] is None else f'{f["past_positive_percent"]}%'
            detail=(short+f'\nNoch maximal +{f["remaining_upper"]} · optimistischer Endstand {f["final_upper"]} · fehlen {f["missing"]}'
                    +f'\nBenötigte Restpunktquote: {required} · bisherige Pluspunktquote (abgeschl. Kapitel): {past}')
            valid_current=self.current_chapter
        self.forecast_text.set(short)
        self.forecast_label.config(fg=color)
        self.sync_spoiler()
        if not window_open:return
        self.chapter_status.set(detail)
        self.chapter_status_label.config(fg=color)
        selected_item=None
        for r in chapter_rows(self.current_rows,valid_current):
            # Future chapter names are shown only inside the optional table.
            name=('▶ ' if r['phase']=='current' else '')+r['chapter']
            val=r['maximum'] if r['maximum'] is not None else '—'
            rem=r['remaining_upper'] if r['remaining_upper'] is not None else '—'
            tags=(r['phase'],) if r['phase'] in ('current','past') else ()
            item=tree.insert('', 'end',values=(name,f"+{r['positive']}",val,f"−{r['negative']}",str(r['net']),rem),tags=tags)
            if r['phase']=='current':selected_item=item
        if selected_item:tree.see(selected_item)
    def toggle_details(self):
        self.expanded=not self.expanded
        if self.expanded:
            self.ui.pack(self.details,fill='both',expand=True,padx=10,pady=(5,10));self.root.geometry('');self.details_btn.config(text='Kompakt')
        else:
            self.details.pack_forget();self.root.geometry('');self.details_btn.config(text='Ereignisse')
    def fill_events(self,records):
        self.tree.delete(*self.tree.get_children())
        for r in reversed(records):
            points=r['points'];tag='positive' if points>0 else ('negative' if points<0 else '')
            self.tree.insert('', 'end',values=(f'{points:+d}',r['comment'] or '(ohne Kommentar)'),tags=(tag,) if tag else ())
    def show_sample(self,msg):
        records=msg['records'];pid=msg['pid'];s=summarize(records);sig=signature(records)
        level=msg.get('level');level_changed=self.last_level!=level
        self.last_level=level
        changed=(self.last_records!=sig or self.last_pid!=pid)
        was_available=self.available
        self.current_rows=records
        if changed:
            if self.last_pid!=pid or (self.last_records is not None and change_summary(self.last_records,sig)['removed']):
                self.reset_chapter()
            if self.last_records is not None and self.last_pid==pid:
                delta=change_summary(self.last_records,sig)
                added=delta['added'];removed=delta['removed']
                if added and not removed:
                    a=added[-1];self.latest.set(f"Neu: {a['points']:+d}  {a['comment']}")
                elif removed or added:self.latest.set('Spielstand / Ereignisliste geaendert')
            else:self.latest.set(f"Letztes Ereignis: {records[-1]['comment']}" if records else '')
            self.fill_events(records)
            self.last_records=sig;self.last_pid=pid
        self.last_score=s['ending_total'];self.available=True;self.score.set(str(s['ending_total']))
        self.breakdown.set(f"+{s['all_positive']} erhalten   −{s['all_negative']} verloren")
        self.progress.set(min(ENDING_THRESHOLD,max(0,s['ending_total'])))
        self.ending.set(threshold_text(s))
        self.ending_label.config(fg=self.GREEN if s['threshold_reached'] else self.WARN)
        self.status.set(f"Live verbunden · {s['all_count']} Einträge")
        warn=f"{s['other_count']} Einträge ohne karma_-Präfix mitgezählt (nur Karma: {s['karma_sum']:+d})" if s['other_count'] else ''
        self.warning.set(warn)
        if changed or level_changed or not was_available:
            self.apply_level();self.fill_chapters()
    def drain(self):
        try:
            while True:
                msg=self.q.get_nowait()
                if msg['kind']=='sample':self.show_sample(msg)
                elif msg['kind']=='unavailable':
                    self.available=False;self.score.set('—');self.status.set(msg['message']);self.progress.set(0)
                    self.ending.set('Hauptspiel: kein aktueller Wert');self.ending_label.config(fg=self.MUTED)
                    self.breakdown.set(f'Letzter gelesener Wert: {self.last_score:+d}' if self.last_score is not None else 'Noch kein Wert')
                    self.warning.set('');self.latest.set('');self.current_rows=[];self.last_level=None;self.reset_chapter();self.fill_chapters()
                elif msg['kind']=='attached':
                    self.status.set('Verbunden · lese Spielerdaten …')
        except queue.Empty:pass
        if not self.stop.is_set():self.root.after(100,self.drain)
    def close(self):
        self.stop.set();self.root.destroy()


def main():
    if sys.platform!='win32' or struct.calcsize('P')!=8:
        raise RuntimeError('64-Bit-Windows und 64-Bit-Python erforderlich.')
    root=tk.Tk();App(root);root.mainloop()

def self_test():
    """Smoke-test the real bundled Tk runtime, catalog, and GUI without the game."""
    if sys.platform!='win32' or struct.calcsize('P')!=8:
        raise RuntimeError('64-Bit-Windows und 64-Bit-Python erforderlich.')
    root=tk.Tk()
    root.withdraw()
    try:
        app=App(root,start_worker=False)
        app.spoiler.layout_bounds_override=(0,0,1920,1040)
        row={'points':1,'comment':'karma_l00_1_guitar_use'}
        level={'path':'2034/l00_intro_1','chapter_id':'l00_1','reason':None}
        app.show_sample({'pid':1,'records':[row],'level':level})
        assert root.title()=='Metro – Moral Tracker'
        assert app.score.get()=='1' and app.chapter_choice.get()=='Sparta'
        assert '+1 / 5' in app.chapter_counts.get()
        assert app.spoiler.mode_choice.get()=='Ausblenden'
        assert not app.spoiler.visible and not app.spoiler.displayed_text()
        app.spoiler.mode_choice.set('Anzeigen')
        app.spoiler._mode_changed()
        assert app.spoiler.visible
        assert 'Gitarre' in app.spoiler.displayed_text()
        assert '✓ Verbucht' in app.spoiler.displayed_text()
        assert 'Leichen' not in app.spoiler.displayed_text()
        app.spoiler.toggle()
        assert not app.spoiler.visible and not app.spoiler.displayed_text()
        app.show_sample({'pid':1,'records':[row],
                         'level':{'path':'2034/l00_intro_2','chapter_id':'l00_2','reason':None}})
        assert app.chapter_choice.get()=='Ashes / Asche'
        assert '+0 / 4' in app.chapter_counts.get()
        assert app.spoiler.visible
        assert 'Gitarre' not in app.spoiler.displayed_text()
        assert 'Leichen' in app.spoiler.displayed_text()
        app.show_sample({'pid':1,'records':[row,{'points':1,'comment':'karma_l00_2_dead_body'}],
                         'level':{'path':'2034/l00_intro_2','chapter_id':'l00_2','reason':None}})
        assert app.spoiler.visible and '✓ Verbucht' in app.spoiler.displayed_text()
        # Verify the actual dropdown callback, both chapter reset modes and
        # manual overrides. No user settings are read or written.
        app.spoiler.mode_choice.set('Ausblenden')
        app.spoiler._mode_changed()
        assert not app.spoiler.visible
        app.spoiler.toggle()
        assert app.spoiler.visible
        app.show_sample({'pid':1,'records':[row], 'level':{'path':'Sparta','chapter_id':'l00_1','reason':None}})
        assert not app.spoiler.visible and not app.spoiler.displayed_text()
        app.spoiler.toggle()
        assert app.spoiler.visible and 'Gitarre' in app.spoiler.displayed_text()
        app.show_sample({'pid':1,'records':[], 'level':{'path':'Sparta','chapter_id':'l00_1','reason':None}})
        assert app.spoiler.visible
        app.spoiler.mode_choice.set('Anzeigen')
        app.spoiler._mode_changed()
        assert app.spoiler.visible
        app.spoiler.toggle()
        assert not app.spoiler.visible
        app.show_sample({'pid':1,'records':[], 'level':{'path':'Ashes','chapter_id':'l00_2','reason':None}})
        assert app.spoiler.visible
        from moral_tasks import chapter_tasks
        # Test all 90 chapter/preset combinations using measured Tk geometry.
        # The model's work areas simulate the corresponding physical desktops.
        assert app.scale_choice.get()==scale_label(100)
        app.open_chapters()
        app.toggle_details()
        app.toggle_details()
        base_font=app.ui.font(10).cget('size')
        base_tree=app.tree.column('p','width')
        for percent,width,height in ((100,1920,1040),(133,2560,1400),(200,3840,2120)):
            app.spoiler.layout_bounds_override=(0,0,width,height)
            current=app.current_chapter
            old_score=app.score.get()
            app.scale_choice.set(scale_label(percent))
            app.change_ui_scale()
            assert app.ui.percent==percent
            assert app.ui.font(10).cget('size')==app.ui.px(base_font)
            assert app.tree.column('p','width')==app.ui.px(base_tree)
            assert app.chapter_tree.column('positive','width')==app.ui.px(60)
            assert app.current_chapter==current and app.score.get()==old_score and app.spoiler.visible
            assert app.spoiler.mode_choice.get()=='Anzeigen'
            for chapter in CHAPTERS:
                app.show_sample({'pid':1,'records':[], 'level':{'path':chapter,'chapter_id':chapter,'reason':None}})
                assert app.spoiler.visible
                assert len(app.spoiler.cards)==len(chapter_tasks([],chapter))
                assert app.spoiler.layout_fits, f"Kapitel {chapter} passt nicht in {width}x{height} bei {percent}%: {root.winfo_reqwidth()}x{root.winfo_reqheight()}"
                root.update_idletasks()
                assert root.winfo_reqwidth()<=width and root.winfo_reqheight()<=height
            app.spoiler.toggle()
            assert not app.spoiler.visible and app.spoiler.mode_choice.get()=='Anzeigen'
            app.spoiler.toggle()
            if sys.stdout is not None:
                print(f'Layout: {percent}% / {width}x{height}: all 30 chapters fit',flush=True)
        app.spoiler.hide()
        assert not app.spoiler.displayed_text()
        # The same chapter stays hidden when changing scale; switching back
        # must restore the original size without cumulative rounding.
        app.spoiler.layout_bounds_override=(0,0,1920,1040)
        app.set_ui_scale(100)
        assert not app.spoiler.visible and app.ui.font(10).cget('size')==base_font
        assert app.tree.column('p','width')==base_tree
        # Regression: 200% -> 100% through the actual combobox selection event.
        # The window is mapped so Windows Tk lays out native entries, not just
        # their requested sizes. Ensure fresh controls, linked values, states
        # and text bounding boxes all survive repeated scaling.
        root.deiconify()
        app.chapter_window.deiconify()
        root.update()
        def combos():
            return (app.main_chapter_combo,app.spoiler.mode_combo,app.scale_combo,app.chapter_combo)
        baseline=tuple(w.winfo_reqheight() for w in combos())
        expected=(app.chapter_choice.get(),app.spoiler.mode_choice.get())
        for percent in (200,100,133,200,100):
            previous=combos()
            app.scale_combo.focus_set()
            app.scale_choice.set(scale_label(percent))
            app.scale_combo.event_generate('<<ComboboxSelected>>',when='tail')
            root.update()
            assert app.ui.percent==percent
            assert all(not w.winfo_exists() for w in previous)
            assert all(w.winfo_exists() for w in combos())
            assert app.main_chapter_combo.get()==expected[0]
            assert app.chapter_combo.get()==expected[0]
            assert app.spoiler.mode_combo.get()==expected[1]
            assert app.scale_combo.get()==scale_label(percent)
            assert app.main_chapter_combo.instate(('disabled',)), app.main_chapter_combo.state()
            assert app.chapter_combo.instate(('disabled',)), app.chapter_combo.state()
            assert app.scale_combo.instate(('readonly','!disabled')), app.scale_combo.state()
            assert not app.spoiler.visible
            if percent==100:
                assert tuple(w.winfo_reqheight() for w in combos())==baseline
                for widget in combos():
                    if widget.winfo_ismapped():
                        x,y,width,height=widget.bbox(0)
                        assert height>0 and y>=0 and y+height<=widget.winfo_height(), (widget,y,height,widget.winfo_height())
        if sys.stdout is not None:
            print('Combobox regression: 200% -> 100% and repeated preset changes passed',flush=True)
        app.close_chapters()
        app.toggle_details()
        app.toggle_details()
        assert len(CHAPTERS)==30 and TOTAL_POSITIVE==202
        assert isinstance(pids(),list)
        def widgets(w):
            for child in w.winfo_children():
                yield child
                yield from widgets(child)
        assert not any(isinstance(w,ttk.Button) and w.cget('text')=='Berichte' for w in widgets(root))
        assert not hasattr(app,'journal')
    finally:
        root.destroy()


if __name__=='__main__':
    if sys.argv[1:]==['--self-test']:
        try:
            self_test()
        except Exception:
            # The GUI executable has no console; use its process exit status.
            if sys.stderr is not None:
                import traceback
                traceback.print_exc()
            sys.exit(1)
    else:
        main()
