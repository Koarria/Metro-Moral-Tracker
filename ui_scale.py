"""Session-only UI scaling: scale text and pixel-based geometry together."""
from __future__ import annotations

import tkinter as tk
from tkinter import font as tkfont, ttk
import weakref

SCALE_PRESETS = {
    '1080p (100 %)': 100,
    '1440p (133 %)': 133,
    '2160p (200 %)': 200,
}
DEFAULT_SCALE = 100


def scaled(value, percent):
    """Integer pixel or point size, rounded half up, without cumulative rounding."""
    if isinstance(value, (tuple, list)):
        return tuple(scaled(v, percent) for v in value)
    return (value * percent + 50) // 100


def scale_label(percent):
    return next(label for label, p in SCALE_PRESETS.items() if p == percent)


class UIScale:
    """Named fonts and remembered *unscaled* geometry for persistent widgets.

    The native Tk/Windows DPI baseline is left intact. The user multiplier is
    relative to the original 100% layout, not a change to the OS DPI setting.
    """
    def __init__(self, root):
        self.root = root
        self.percent = DEFAULT_SCALE
        self._fonts = {}
        self._defaults = []
        self._configured = weakref.WeakKeyDictionary()
        self._packed = weakref.WeakKeyDictionary()
        self.style = ttk.Style(root)
        for name in ('TkDefaultFont', 'TkTextFont', 'TkHeadingFont', 'TkMenuFont'):
            f = tkfont.nametofont(name, root=root)
            self._defaults.append((f, int(f.cget('size'))))
        self._rowheight = int(self.style.lookup('Treeview', 'rowheight') or 20)
        self._progress_thickness = int(self.style.lookup('Horizontal.TProgressbar', 'thickness') or 16)
        root.option_add('*TCombobox*Listbox.font', 'TkTextFont')
        for name in ('TButton', 'TCheckbutton', 'Treeview'):
            self.style.configure(name, font='TkDefaultFont')
        self.style.configure('Treeview.Heading', font='TkHeadingFont')

    @property
    def factor(self):
        return self.percent / 100

    def px(self, value):
        return scaled(value, self.percent)

    def font(self, size, weight='normal'):
        key = (size, weight)
        if key not in self._fonts:
            self._fonts[key] = tkfont.Font(self.root, family='Segoe UI',
                                         size=max(1, self.px(size)), weight=weight)
        return self._fonts[key]

    def _scale_options(self, options):
        return {key: self.px(value) for key, value in options.items()}

    def configure(self, widget, **pixel_options):
        # Only explicit pixel metrics should be passed here; combobox widths
        # are character units and already follow their font.
        self._configured.setdefault(widget, {}).update(pixel_options)
        widget.configure(**self._scale_options(pixel_options))
        return widget

    def frame(self, parent, **kwargs):
        metrics = {k: kwargs.pop(k) for k in ('padx', 'pady') if k in kwargs}
        return self.configure(tk.Frame(parent, **kwargs), **metrics)

    def label(self, parent, **kwargs):
        metrics = {k: kwargs.pop(k) for k in ('padx', 'pady', 'wraplength') if k in kwargs}
        return self.configure(tk.Label(parent, **kwargs), **metrics)

    def pack(self, widget, **kwargs):
        metrics = {k: kwargs.pop(k) for k in ('padx', 'pady', 'ipadx', 'ipady') if k in kwargs}
        self._packed[widget] = metrics
        widget.pack(**kwargs, **self._scale_options(metrics))

    def recreate_combobox(self, widget, callback):
        """Recreate the native entry after a font change.

        Windows Tk can retain the old text baseline when a focused ttk
        combobox shrinks. Recreating the widget also resets its popdown;
        the linked StringVar, native state and pack order are preserved.
        """
        parent = widget.master
        options = {name: widget.cget(name) for name in (
            'font', 'textvariable', 'values', 'width',
            'height', 'justify', 'exportselection', 'takefocus', 'style',
        )}
        # Query the real ttk state flags rather than the legacy -state
        # configuration value (which can be a Tcl object or be stale).
        options['state'] = ('disabled' if widget.instate(('disabled',)) else
                            'readonly' if widget.instate(('readonly',)) else 'normal')
        geometry = widget.pack_info()
        siblings = parent.pack_slaves()
        index = siblings.index(widget)
        if index + 1 < len(siblings):
            geometry['before'] = siblings[index + 1]
        padding = self._packed.pop(widget, {})
        try:
            had_focus = widget.focus_get() == widget
        except (KeyError, tk.TclError):
            had_focus = False
        widget.destroy()
        replacement = ttk.Combobox(parent, **options)
        replacement.pack(**geometry)
        self._packed[replacement] = padding
        replacement.bind('<<ComboboxSelected>>', callback)
        replacement.selection_clear()
        if had_focus:
            replacement.focus_set()
        return replacement

    def set(self, percent):
        if percent not in SCALE_PRESETS.values():
            raise ValueError('Unknown UI scale')
        if percent == self.percent:
            return False
        self.percent = percent
        for (size, _), f in self._fonts.items():
            f.configure(size=max(1, self.px(size)))
        for f, size in self._defaults:
            n = max(1, self.px(abs(size)))
            f.configure(size=n if size >= 0 else -n)
        # Native ttk controls follow the named default fonts. Treeview rows
        # also need explicit height because the default row height is fixed.
        self.style.configure('Horizontal.TProgressbar', thickness=self.px(self._progress_thickness))
        self.style.configure('Treeview', rowheight=max(self.px(self._rowheight),
                       tkfont.nametofont('TkDefaultFont', root=self.root).metrics('linespace') + self.px(3)))
        for widget, opts in list(self._configured.items()):
            if widget.winfo_exists():
                widget.configure(**self._scale_options(opts))
        for widget, opts in list(self._packed.items()):
            if widget.winfo_exists() and widget.winfo_manager() == 'pack':
                widget.pack_configure(**self._scale_options(opts))
        return True
