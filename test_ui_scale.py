import unittest
from ui_scale import SCALE_PRESETS, DEFAULT_SCALE, scaled, scale_label, UIScale
from spoiler_layout import layout_options
from unittest.mock import Mock, patch

class ScaleTests(unittest.TestCase):
    def test_presets(self):
        self.assertEqual(list(SCALE_PRESETS.values()), [100, 133, 200])
        self.assertEqual(DEFAULT_SCALE,100)
        for label,percent in SCALE_PRESETS.items():
            self.assertEqual(scale_label(percent),label)
    def test_geometry_and_padding(self):
        self.assertEqual(scaled(450,100),450)
        self.assertEqual(scaled(450,133),599)
        self.assertEqual(scaled(450,200),900)
        self.assertEqual(scaled((0,10),133),(0,13))
        self.assertEqual(scaled((5,10),200),(10,20))
        self.assertEqual(scaled(34,133),45)
    def test_exact_baseline_after_switch(self):
        ui=UIScale.__new__(UIScale)
        ui.percent=100
        for p in (133,200,100,133,100):
            ui.percent=p
            self.assertEqual(ui.px(450),scaled(450,p))
        self.assertEqual(ui.px(450),450)
    def test_spoiler_layout_preserves_logical_width(self):
        for p,available in ((100,1400),(133,1862),(200,2800)):
            factor=p/100
            cols,w,size=next(layout_options(13,int(available/factor)))
            self.assertEqual((cols,w,size),(2,440,10))
            self.assertLessEqual(scaled(cols*w+(cols-1)*8+30,p),available)
    def test_invalid_preset_rejected(self):
        ui=UIScale.__new__(UIScale)
        ui.percent=100
        with self.assertRaises(ValueError):
            ui.set(150)
        self.assertEqual(ui.percent,100)
    def test_switch_uses_original_geometry_and_font_sizes(self):
        ui=UIScale.__new__(UIScale)
        ui.root=Mock()
        ui.percent=100
        font=Mock()
        default=Mock()
        widget=Mock()
        widget.winfo_exists.return_value=True
        widget.winfo_manager.return_value='pack'
        ui._fonts={(10,'bold'):font}
        ui._defaults=[(default,9)]
        ui._configured={widget:{'wraplength':330}}
        ui._packed={widget:{'padx':(4,8),'pady':5}}
        ui._rowheight=20
        ui._progress_thickness=16
        ui.style=Mock()
        with patch('ui_scale.tkfont.nametofont') as named:
            named.return_value.metrics.return_value=16
            self.assertTrue(ui.set(133))
            font.configure.assert_called_with(size=13)
            default.configure.assert_called_with(size=12)
            widget.configure.assert_called_with(wraplength=439)
            widget.pack_configure.assert_called_with(padx=(5,11),pady=7)
            self.assertTrue(ui.set(200))
            font.configure.assert_called_with(size=20)
            widget.configure.assert_called_with(wraplength=660)
            self.assertTrue(ui.set(100))
            font.configure.assert_called_with(size=10)
            default.configure.assert_called_with(size=9)
            widget.configure.assert_called_with(wraplength=330)
            widget.pack_configure.assert_called_with(padx=(4,8),pady=5)
            self.assertFalse(ui.set(100))

    def test_recreate_combobox_keeps_values_state_and_pack_order(self):
        ui=UIScale.__new__(UIScale)
        widget,parent,sibling,replacement,callback=(Mock() for _ in range(5))
        widget.master=parent
        options={'font':'TkTextFont','state':'readonly','textvariable':'PY_VAR1',
                 'values':('A','B'),'width':15,'height':10,'justify':'left',
                 'exportselection':1,'takefocus':'ttk::takefocus','style':''}
        widget.cget.side_effect=options.__getitem__
        widget.instate.side_effect=lambda flags: flags==('readonly',)
        geometry={'in':parent,'side':'left','fill':'x','expand':1,'padx':8}
        widget.pack_info.return_value=geometry.copy()
        parent.pack_slaves.return_value=[widget,sibling]
        widget.focus_get.return_value=widget
        ui._packed={widget:{'padx':6}}
        with patch('ui_scale.ttk.Combobox',return_value=replacement) as create:
            self.assertIs(ui.recreate_combobox(widget,callback),replacement)
            create.assert_called_once_with(parent,**options)
        widget.destroy.assert_called_once()
        replacement.pack.assert_called_once_with(**geometry,before=sibling)
        replacement.bind.assert_called_once_with('<<ComboboxSelected>>',callback)
        replacement.selection_clear.assert_called_once()
        replacement.focus_set.assert_called_once()
        self.assertEqual(ui._packed,{replacement:{'padx':6}})

if __name__=='__main__':unittest.main()
