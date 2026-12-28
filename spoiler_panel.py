"""Configurable chapter checklist. All tasks appear at once, no scrollbar."""
from __future__ import annotations
import tkinter as tk
from tkinter import ttk
from chapters import CHAPTERS
from moral_tasks import CHAPTER_NOTES, chapter_tasks, chapter_task_summary
from spoiler_layout import layout_options, split_rows, work_area, keep_window_on_screen

STATUS_LABEL={
    'done':'✓ Verbucht',
    'partial':'◐ Teilweise',
    'open':'○ Offen',
    'penalty':'✗ Abzug verbucht',
    'avoid':'⚠ Vermeiden',
}
CONFIDENCE_LABEL={'guide':'','approx':'≈','id':'?'}
DEFAULT_SHOW=False
MODE_LABELS={False:'Ausblenden',True:'Anzeigen'}

class SpoilerVisibility:
    """Use the chosen default on new chapters, allow a temporary override."""
    def __init__(self,show_by_default=DEFAULT_SHOW):
        self.chapter=None
        self.last_known=None
        self.show_by_default=bool(show_by_default)
        self.requested=self.show_by_default
    @property
    def visible(self):
        return self.chapter is not None and self.requested
    def update(self,available,chapter):
        current=chapter if available and chapter in CHAPTERS else None
        if current is not None and current!=self.last_known:
            self.requested=self.show_by_default
            self.last_known=current
        self.chapter=current
        return self.visible
    def set_default(self,show):
        show=bool(show)
        if show!=self.show_by_default:
            self.show_by_default=show
            self.requested=show
        return self.visible
    def toggle(self):
        if self.chapter is not None:self.requested=not self.requested
        return self.visible

def format_task(r):
    n=r['instances'];p=r['points']
    value=f'{p*n:+d} Punkte'
    if n>1:value+=f' ({p:+d} je) · {r["earned"]}/{n}'
    title=f'{STATUS_LABEL[r["status"]]} · {value}'
    prefix=CONFIDENCE_LABEL[r['confidence']]
    uncertainty=f'{prefix} {r["comment"].removeprefix("karma_")}' if prefix else ''
    return title,r['hint'],uncertainty

class SpoilerPanel:
    def __init__(self,root,controls,*,host,dashboard,bg,panel,fg,muted,green,red,warn,ui):
        self.root=root;self.host=host;self.dashboard=dashboard;self.ui=ui
        self.visibility=SpoilerVisibility()
        self.chapter=None;self.records=[];self.manual=False;self.visible=False
        self.layout_bounds_override=None
        self.layout_fits=False;self.layout_choice=None;self.cards=[]
        self.colors={'done':green,'partial':warn,'open':muted,'penalty':red,'avoid':warn}
        self.bg=bg;self.panel=panel;self.fg=fg;self.muted=muted;self.warn=warn
        self.button=ttk.Button(controls,text='Spoiler anzeigen',command=self.toggle,state='disabled')
        ui.pack(self.button,side='right',padx=(4,0))
        mode_row=ui.frame(dashboard,bg=bg)
        ui.pack(mode_row,fill='x',padx=10,pady=(0,8))
        ui.pack(ui.label(mode_row,text='Spoiler bei Kapitelwechsel:',bg=bg,fg=muted,
                 font=ui.font(9)),side='left')
        self.mode_choice=tk.StringVar(value=MODE_LABELS[self.visibility.show_by_default])
        self.mode_combo=ttk.Combobox(mode_row,font='TkTextFont',state='readonly',values=tuple(MODE_LABELS.values()),
                                    textvariable=self.mode_choice,width=13)
        ui.pack(self.mode_combo,side='right')
        self.mode_combo.bind('<<ComboboxSelected>>',self._mode_changed)
        self.frame=ui.frame(host,bg=panel,padx=10,pady=8)
        self.heading=tk.StringVar()
        self.heading_label=tk.Label(self.frame,textvariable=self.heading,bg=panel,fg=fg,
                                    font=ui.font(11,'bold'),justify='left',anchor='w')
        ui.pack(self.heading_label,anchor='w',fill='x',pady=(0,6))
        self.note=tk.Label(self.frame,bg=panel,fg=muted,font=ui.font(9),justify='left',anchor='w')
        self.body=tk.Frame(self.frame,bg=panel)
        self.body.pack(fill='both',expand=True)
        self.footer=tk.Label(self.frame,bg=panel,fg=muted,font=ui.font(9),justify='left',anchor='w')
        ui.pack(self.footer,fill='x',pady=(6,0))
        self.render_key=None
    def _mode_changed(self,_event=None):
        value=self.mode_choice.get()
        for show,label in MODE_LABELS.items():
            if value==label:
                self.set_default_mode(show)
                return
    def set_default_mode(self,show):
        """Apply immediately for the current tracker session only."""
        if type(show) is not bool:return
        self.mode_choice.set(MODE_LABELS[show])
        self.visibility.set_default(show)
        if self.visibility.visible:self.show()
        else:self._hide_display()
    def update_context(self,available,chapter,records,manual=False):
        self.visibility.update(available,chapter)
        self.chapter=self.visibility.chapter
        self.records=records if self.chapter else []
        self.manual=manual
        self.button.config(state='normal' if self.chapter else 'disabled')
        if self.visibility.visible:self.show()
        else:self._hide_display()
    def toggle(self):
        if self.visibility.toggle():self.show()
        else:self._hide_display()
    def hide(self):
        self.visibility.requested=False
        self._hide_display()
    def show(self):
        if self.chapter is None:return
        if not self.visible:
            self.visible=True
            self.ui.pack(self.frame,side='left',anchor='n',fill='both',expand=True,padx=(0,10),pady=(10,10))
        self.button.config(text='Spoiler ausblenden')
        self.render()
    def _hide_display(self):
        if self.visible:
            self.frame.pack_forget()
            self.root.geometry('')
        self.visible=False;self.render_key=None
        self.button.config(text='Spoiler anzeigen')
        self.heading.set('')
        self.note.config(text='')
        self.note.pack_forget()
        for w in self.body.winfo_children():w.destroy()
        self.cards=[]
    def _build(self,rows,columns,width,size):
        # Rebuild only for layout selection or chapter change. Each row is a
        # normal label, not a text box/canvas that can hide content.
        for w in self.body.winfo_children():w.destroy()
        for i in range(3):self.body.grid_columnconfigure(i,minsize=0,weight=0)
        self.cards=[]
        ui=self.ui;p=ui.px
        width=p(width)
        total_width=columns*width+(columns-1)*p(8)
        self.heading_label.config(wraplength=total_width)
        self.note.config(wraplength=total_width,font=ui.font(max(8,size-1)))
        self.footer.config(wraplength=total_width,font=ui.font(max(8,size-1)))
        for i,group in enumerate(split_rows(rows,columns)):
            col=tk.Frame(self.body,bg=self.panel)
            col.grid(row=0,column=i,sticky='new',padx=(0,p(8) if i<columns-1 else 0))
            self.body.grid_columnconfigure(i,minsize=width,weight=1)
            for r in group:
                holder=tk.Frame(col,bg=self.bg,padx=p(8),pady=p(3))
                holder.pack(fill='x',pady=(0,p(4)))
                ho=tk.Label(holder,bg=self.bg,font=ui.font(size,'bold'),justify='left',
                            anchor='w',wraplength=width-p(18))
                ho.pack(fill='x')
                desc=tk.Label(holder,bg=self.bg,font=ui.font(size),justify='left',
                              anchor='w',wraplength=width-p(18))
                desc.pack(fill='x')
                uncertainty=tk.Label(holder,bg=self.bg,fg=self.warn,font=ui.font(max(8,size-1)),
                                      justify='left',anchor='w',wraplength=width-p(18))
                if r['confidence']!='guide':uncertainty.pack(fill='x')
                self.cards.append((r['comment'],ho,desc,uncertainty))
        self._update_cards(rows)
    def _update_cards(self,rows):
        by_id={r['comment']:r for r in rows}
        for comment,ho,desc,uncertainty in self.cards:
            r=by_id[comment]
            header,hint,unsure=format_task(r)
            color=self.colors[r['status']]
            ho.config(text=header,fg=color)
            desc.config(text=hint,fg=color)
            uncertainty.config(text=unsure)
    def displayed_text(self):
        if not self.visible:return ''
        return '\n'.join([self.heading.get(),self.note.cget('text')]+
                         [w.cget('text') for _,*ws in self.cards for w in ws])
    def render(self):
        if not self.visible or not self.chapter:return
        rows=chapter_tasks(self.records,self.chapter)
        stats=chapter_task_summary(rows)
        mode=' · manuell gewählt' if self.manual else ''
        self.heading.set(f'Moral-Aufgaben · {CHAPTERS[self.chapter]}{mode}\n'
                         f'{stats["positive_done"]}/{stats["positive_total"]} Plus-Ereignisse verbucht · '
                         f'{stats["negative_done"]} Minustrigger ausgelöst')
        note=CHAPTER_NOTES.get(self.chapter,'')
        if note:
            self.note.config(text=note)
            self.ui.pack(self.note,fill='x',before=self.body,pady=(0,6))
        else:
            self.note.config(text='');self.note.pack_forget()
        footer='Offen = noch nicht verbucht, nicht unbedingt noch erreichbar. Vermeiden = bisher kein Abzug. ≈ / ? = Hinweis unsicher.'
        if stats['overflow']:footer+=' Zusätzliche Buchungen über dem Skriptkatalog.'
        self.footer.config(text=footer)
        area=self.layout_bounds_override or work_area(self.root)
        key=(self.chapter,area,self.ui.percent)
        # Re-use the labels on routine moral updates, but verify the new
        # content still fits (some statuses are wider).
        self.root.update_idletasks()
        p=self.ui.px
        available_width=(area[2]-area[0])-max(p(450),self.dashboard.winfo_reqwidth())-p(20)
        available_height=(area[3]-area[1])-p(58)
        def fits():
            self.root.update_idletasks()
            return (self.frame.winfo_reqwidth()+p(10)<=available_width
                    and self.frame.winfo_reqheight()+p(20)<=available_height
                    and self.dashboard.winfo_reqheight()<=available_height)
        if self.render_key==key and self.cards:
            self._update_cards(rows)
            self.layout_fits=fits()
            if self.layout_fits:
                self.root.geometry('')
                self.root.update_idletasks()
                if self.layout_bounds_override is None:keep_window_on_screen(self.root,area)
                return
        best=None
        self.layout_fits=False
        for cols,width,size in layout_options(len(rows),int(available_width/self.ui.factor)):
            self._build(rows,cols,width,size)
            self.root.update_idletasks()
            w,h=self.frame.winfo_reqwidth()+p(10),self.frame.winfo_reqheight()+p(20)
            overflow=max(0,w-available_width)+max(0,h-available_height)
            if best is None or overflow<best[0]:best=(overflow,(cols,width,size))
            if fits():
                self.layout_fits=True
                self.layout_choice=(cols,width,size)
                break
        if not self.layout_fits and best:
            # Even when a tiny screen cannot physically fit every row, never
            # delete tasks or add a scrollbar. Use the best complete layout.
            self.layout_choice=best[1]
            self._build(rows,*best[1])
        self.render_key=key
        self.root.geometry('')
        self.root.update_idletasks()
        if self.layout_bounds_override is None:keep_window_on_screen(self.root,area)
