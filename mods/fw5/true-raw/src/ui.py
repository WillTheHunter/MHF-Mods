"""Config page of True Raw Display (runs inside the Mod Manager).  Each switch is applied immediately: config.txt ([mod] section) is written and the mod is reloaded in the running game."""
import os, struct, configparser
from PySide6.QtCore import Qt, QTimer
from PySide6.QtGui import QFont
from PySide6.QtWidgets import QWidget, QVBoxLayout, QHBoxLayout, QLabel
from mm.theme import Panel, Toggle
from mm import filepatch
from mm.patchui import PatchPanel

ROWS = [("raw", "TRUE RAW", "Removes the weapon-class raw multiplier from the menus (e.g. Great Sword 480 -> real raw). Display only - damage is not changed."),
        ("element_status", "TRUE ELEMENT / STATUS", "Shows element and status values divided by 10 (200 shows as 20, 150 as 15). Display only.")]

# wording used when the game DLL is already patched to show the true values: the switches then mean "bloat" (go back to the game's original numbers)
BLOAT = {"raw": ("BLOATED RAW", "Your mhfo.dll is patched, so the weapon screens already show TRUE raw. Switch this ON to show the game's original multiplied number again (e.g. Great Sword 480) while the Mod Manager runs. Display only."),
         "element_status": ("BLOATED ELEMENT / STATUS", "Your mhfo.dll is patched, so element and status already show TRUE values (200 as 20). Switch this ON to show the game's original x10 numbers (200, 150) again while the Mod Manager runs. Display only.")}

def key_state(data):
    """{option key: True when the DLL already holds the patched (true) bytes}"""
    res_ = {}
    for e in file_patch_plan(data, {"raw": "1", "element_status": "1"}):
        k = "raw" if e.name == "raw table" else "element_status"; res_[k] = res_.get(k, True) and data[e.off:e.off + len(e.new)] == e.new
    return res_

def _cp(path):
    c = configparser.ConfigParser(interpolation=None, delimiters=("=",)); c.optionxform = str
    try: c.read(path, encoding="utf-8")
    except Exception: pass
    return c

def _read(path):
    c = _cp(path); return dict(c["mod"]) if c.has_section("mod") else {}

# Element / status text comes from the game's data files (mhfpac.bin), so the DLL itself is taught to drop the final "0": a small routine in the unused end of its
# code section, entered from the start of sprintf and vsnprintf, prints a format that ends in "%3d0" / "%2d0" without that "0".
HOOK_STOCK = bytes.fromhex("558bec83ec20")
CAVE_RVA = 0x9E4120
CAVE = bytes.fromhex("9c608d5c242ce825000000619d5589e583ec20e9b531feff9c608d5c2430e80d000000619d5589e583ec20e93e4ffeff8b3385f6744931c9803c0e0074074183f92972f4c383f9047235807c0eff30752e807c0efe647527807c0efc257520807c0efd337407807c0efd327512e8000000005f83c712893b49fcf3a4c60700c3")
CAVE_ROOM = 176                                                                     # code + the 44-byte text buffer it fills at run time
HOOKS = ((0x9C72E7, bytes.fromhex("e934ce010090")), (0x9C9088, bytes.fromhex("e9abb0010090")))        # sprintf, vsnprintf

def file_patch_plan(data, vals):
    """Forward.5 mhfo.dll: the raw-multiplier table (11 dwords), the two '%3d0' / '%2d0' format strings and the text-format routine"""
    out = []
    if str(vals.get("raw", "1")) not in ("0", ""):
        stock = struct.pack("<11I", 480, 120, 520, 230, 140, 120, 140, 480, 520, 230, 120); out.append(filepatch.Entry(filepatch.rva_to_off(data, 0xB75030), struct.pack("<11I", *([100] * 11)), stock, "raw table"))
    if str(vals.get("element_status", "1")) not in ("0", ""):
        for rva in (0xC0817B, 0xC08183): out.append(filepatch.Entry(filepatch.rva_to_off(data, rva), b"\0", b"0", "element/status format"))
        out.append(filepatch.Entry(filepatch.rva_to_off(data, CAVE_RVA), CAVE.ljust(CAVE_ROOM, b"\0"), bytes(CAVE_ROOM), "element/status routine"))
        for rva, new in HOOKS: out.append(filepatch.Entry(filepatch.rva_to_off(data, rva), new, HOOK_STOCK, "element/status hook"))
    return out

class Page(QWidget):
    def __init__(self, here, version, parent=None, compact=False):
        super().__init__(parent); self.compact = compact; self.here = here; self.cfg = os.path.join(here, "config.txt"); self.vals = {"raw": "1", "element_status": "1"}; self.vals.update(_read(self.cfg))
        self.patched = {}; self.roww = {}
        v = QVBoxLayout(self); v.setContentsMargins(0, 0, 0, 0); v.setSpacing(4 if compact else 14)
        note = QLabel("Each switch applies immediately to the running game (the mod reloads itself). Turning the mod off in the manager restores everything.")
        note.setWordWrap(True); note.setStyleSheet("color:#90a4b4;font-size:13px;"); v.addWidget(note); note.setVisible(not compact)
        for key, title, desc in ROWS:
            pn = Panel(corners=True, radius=6); h = QHBoxLayout(pn); h.setContentsMargins(*((8, 4, 8, 4) if compact else (24, 16, 24, 16))); h.setSpacing(10 if compact else 18)
            t = Toggle(); t.setCheckedInstant(self.vals.get(key, "1") not in ("0", "")); t.toggledUser.connect(lambda on, k=key: self.set(k, (not on) if self.patched.get(k) else on)); h.addWidget(t)
            col = QVBoxLayout(); col.setSpacing(3); a = QLabel(title); a.setStyleSheet("color:#f1ebdf;font-size:20px;font-weight:700;letter-spacing:1px;background:transparent;")
            b = QLabel(desc); b.setWordWrap(True); b.setStyleSheet("color:#90a4b4;font-size:14px;background:transparent;"); col.addWidget(a); col.addWidget(b); h.addLayout(col, 1); v.addWidget(pn); self.roww[key] = (t, a, b, title, desc)
            if compact: b.setVisible(False); a.setStyleSheet("color:#f1ebdf;font-size:13px;font-weight:700;background:transparent;")
        if version == "F5": self.pp = PatchPanel(lambda data: file_patch_plan(data, self.vals), self, on_change=self.wording, data_plans={"mhfpac.bin": lambda data: []}, extra=" Everything is written into mhfo.dll only; mhfpac.bin is not changed ('Restore original' still undoes a change an older version made to it)."); v.addWidget(self.pp)
        v.addStretch(); QTimer.singleShot(50, self.wording)
        if compact and getattr(self, "pp", None) is not None: self.pp.setVisible(False)
    def wording(self):
        if self.compact and getattr(self, "pp", None) is not None: self.pp.setVisible(False)
        """read the DLL: if it is already patched the switches are worded (and work) the other way round"""
        pp = getattr(self, "pp", None); p = pp.path() if pp else None
        try: self.patched = key_state(open(p, "rb").read()) if p else {}
        except Exception: self.patched = {}
        for k, (t, a, b, title, desc) in self.roww.items():
            pt = bool(self.patched.get(k)); a.setText(BLOAT[k][0] if pt else title) if k in BLOAT else None; b.setText(BLOAT[k][1] if pt else desc) if k in BLOAT else None; a.setToolTip(BLOAT[k][1] if pt else desc) if k in BLOAT else a.setToolTip(desc)
            on = self.vals.get(k, "1") not in ("0", ""); t.setCheckedInstant((not on) if pt else on)
    def set(self, key, on):
        self.vals[key] = "1" if on else "0"
        c = _cp(self.cfg)                                   # keeps the [manager] section (name/author/categories...) untouched
        if not c.has_section("mod"): c.add_section("mod")
        for k, val in self.vals.items(): c["mod"][k] = val
        with open(self.cfg, "w", encoding="utf-8") as f:
            f.write("; config.txt - edit here or in the Mod Manager (Edit button).\n"); c.write(f, space_around_delimiters=False)
        d = self.window()                                   # the manager's ConfigDialog -> reload the mod in the game
        try: d.app.bump(d.mod)
        except Exception: pass
        if hasattr(self, "pp"): self.pp.refresh_status()

def create_widget(mod_dir, version, parent=None, compact=False): return Page(mod_dir, version, parent, compact)
