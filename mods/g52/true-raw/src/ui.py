"""Config page of True Raw Display (runs inside the Mod Manager).  Each switch is applied immediately: config.txt ([mod] section) is written and the mod is reloaded in the running game."""
import os, hashlib, threading, configparser, importlib.util
from PySide6.QtCore import Qt, QTimer
from PySide6.QtGui import QFont
from PySide6.QtWidgets import QWidget, QVBoxLayout, QHBoxLayout, QLabel
from mm.theme import Panel, Toggle, Btn
from mm import store

# wording used when the permanent true raw is installed: the raw switch then means "bloat" (go back to the game's original numbers), exactly like on Forward.5
BLOAT = {"element_status": ("BLOATED ELEMENT / STATUS", "Permanent true values are installed, so element and status already show TRUE values. Switch this ON to show the game's original x10 numbers again while the Mod Manager runs. Display only."),
         "raw": ("BLOATED RAW", "Permanent true raw is installed, so the weapon screens already show TRUE raw. Switch this ON to show the game's original multiplied number again (e.g. Great Sword 480) while the Mod Manager runs. Display only.")}

ROWS = [("raw", "TRUE RAW", "Removes the weapon-class raw multiplier from the menus (e.g. Great Sword 480 -> real raw). Display only - damage is not changed."),
        ("element_status", "TRUE ELEMENT / STATUS", "Shows element and status values divided by 10 (200 shows as 20, 150 as 15). Display only.")]

def _cp(path):
    c = configparser.ConfigParser(interpolation=None, delimiters=("=",)); c.optionxform = str
    try: c.read(path, encoding="utf-8")
    except Exception: pass
    return c

def _read(path):
    c = _cp(path); return dict(c["mod"]) if c.has_section("mod") else {}

# ---- permanent patch: patcher.py (plain Python) builds an unpacked, patched mhfo.dll out of the player's own file.  The original is renamed to the backup.
STOCK_SHA = "8ead2e3cebc9131233cafa8bc210932c46d958d9cd3bbcfbf0aa04f134da37e1"      # the packed G5.2 mhfo.dll this was made from
PATCHED_SHA = "6e2e352fc38e2261738ffab54b12b9cef3f6db81ca6661430c5cf75bde35f0ff"
BAK, HAND = ".mhfmm.bak", ".original"

_seen = {}
def sha(path):
    try:
        st = os.stat(path); key = (path, st.st_size, st.st_mtime_ns)
        if key not in _seen:
            with open(path, "rb") as f: _seen[key] = hashlib.sha256(f.read()).hexdigest()
        return _seen[key]
    except OSError: return None

def state(dll):
    """'original' | 'patched' | 'unknown' | 'missing'"""
    h = sha(dll)
    return "missing" if h is None else "original" if h == STOCK_SHA else "patched" if h == PATCHED_SHA else "unknown"

def backup_of(dll):
    """a file next to the DLL that really is the original, or None"""
    for p in (dll + BAK, dll + HAND):
        if sha(p) == STOCK_SHA: return p
    return None

def load_patcher(here):
    spec = importlib.util.spec_from_file_location("trueraw_g5_patcher", os.path.join(here, "patcher.py")); m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m

def build_patched(dll, out, here, progress=None):
    """writes the patched copy of dll to out; returns None, or why it failed"""
    patcher = load_patcher(here)
    with open(dll, "rb") as f: old = f.read()
    try: new = patcher.build(old, progress)
    except patcher.PatchError as ex: return str(ex)
    with open(out, "wb") as f: f.write(new)
    _seen.clear()
    if sha(out) != PATCHED_SHA: return "the written file does not match - disk problem?"
    return None

def log(text):
    try: store.mlog("True Raw G5: " + text, "ERROR")
    except Exception: pass

def apply_patch(dll, here, progress=None):
    st = state(dll)
    if st == "patched": return "Already patched - nothing to do."
    if st != "original": return "Not patched: mhfo.dll is not the G5.2 file this mod was made for, so it was left alone."
    # the original file itself is renamed to the backup (never rewritten, so it keeps its date); the patched DLL is a new file
    bak, tmp = dll + BAK, dll + ".mhfmm.new"
    try:
        _seen.clear()
        why = build_patched(dll, tmp, here, progress)
        if why:
            log("permanent patch failed: %s" % why); return "Not patched, nothing was changed: %s." % why
        if os.path.exists(bak) and sha(bak) != STOCK_SHA: os.replace(bak, bak + ".old")    # an unrelated older backup: keep it under another name
        os.replace(dll, bak)
        try: os.replace(tmp, dll)
        except OSError:
            os.replace(bak, dll); raise
    finally:
        _seen.clear()
        if os.path.exists(tmp): os.remove(tmp)
    return "Patched. Your original is now %s." % os.path.basename(bak)

def restore(dll):
    st = state(dll)
    if st == "original": return "mhfo.dll is already the original."
    if st != "patched": return "Left alone: mhfo.dll is neither the original nor this mod's patched file (was the game updated?)."
    src = backup_of(dll)
    if not src: return "Could not restore: no copy of the original mhfo.dll was found next to it (%s)." % os.path.basename(dll + BAK)
    os.replace(src, dll); _seen.clear()                                                    # the original file itself moves back, date and all
    return "The original mhfo.dll is back."

# ---- version 1.1.0 put its own small dinput8.dll in the game folder instead; take that away again
MARK = b"TRUERAW-G5-LOADER"
NAME, NEXT, KEPT, CFG = "dinput8.dll", "dinput8_next.dll", "dinput8_tr_next.dll", "trueraw_g5.txt"
def _has(path, *marks):
    try:
        with open(path, "rb") as f: b = f.read()
    except OSError: return False
    return any(m in b for m in marks)

def loader_path(d):
    """where our loader sits in the game folder: dinput8.dll, or dinput8_next.dll behind the manager's own 'stalker'.  None: not installed"""
    for n in (NAME, NEXT):
        p = os.path.join(d, n)
        if _has(p, MARK): return p
    return None

def loader_remove(d):
    p = loader_path(d)
    if p:
        os.remove(p); kept = os.path.join(d, KEPT)
        if os.path.isfile(kept): os.replace(kept, p)
    c = os.path.join(d, CFG)
    if os.path.isfile(c): os.remove(c)

class PermPanel(Panel):
    def __init__(self, here, parent=None, on_change=None):
        super().__init__(corners=True, radius=6); self.here = here; self.on_change = on_change
        v = QVBoxLayout(self); v.setContentsMargins(24, 14, 24, 14); v.setSpacing(8)
        a = QLabel("PERMANENT PATCH - NO MOD MANAGER NEEDED"); a.setStyleSheet("color:#f1ebdf;font-size:17px;font-weight:700;letter-spacing:1px;background:transparent;"); v.addWidget(a)
        b = QLabel("Builds a patched mhfo.dll from your own file, with true raw, element and status, so they show without the Mod Manager. Your original is renamed to mhfo.dll.mhfmm.bak; "
                   "'Restore original' renames it back. The patched file is about twice as large. Close the game first.")
        b.setWordWrap(True); b.setStyleSheet("color:#90a4b4;font-size:13px;background:transparent;"); v.addWidget(b)
        self.st = QLabel(""); self.st.setWordWrap(True); self.st.setMinimumHeight(34); self.st.setStyleSheet("color:#e7c98b;font-size:13px;background:transparent;"); v.addWidget(self.st)
        row = QHBoxLayout(); self.busy = None; x = self.bt_apply = Btn("Apply permanent patch", "green", font_px=14, pad=22, height=38); y = self.bt_restore = Btn("Restore original", "slate", font_px=14, pad=22, height=38)
        x.clicked.connect(self.do_apply); y.clicked.connect(self.do_restore); row.addWidget(x); row.addWidget(y); row.addStretch(); v.addLayout(row)
        QTimer.singleShot(0, self.refresh_status)
    def app(self):
        d = self.window(); a = getattr(d, "app", None) if d is not self else None
        return a if hasattr(a, "game_path") else None
    def gdir(self):
        a = self.app(); gp = a.game_path() if a else None
        return os.path.dirname(store.game_exe_of(gp) or gp) if gp else None
    def dll(self):
        d = self.gdir(); return os.path.join(d, "mhfo.dll") if d else None
    def is_on(self):
        p = self.dll(); return bool(p) and state(p) == "patched"
    def refresh_status(self):
        if self.busy: return
        p = self.dll()
        if not p: self.st.setText("Game not found - set the game executable in Settings."); return
        st = state(p)
        text = {"original": "original (not patched).", "patched": "patched: true raw, element and status are in mhfo.dll.",
                "missing": "there is no mhfo.dll next to the game executable.", "unknown": "mhfo.dll is a different file from the one this mod was made for; it will not be touched."}[st]
        if st == "patched" and not backup_of(p): text += " No backup of the original was found next to it."
        if loader_path(os.path.dirname(p)): text += " The older dinput8.dll patch is still installed; either button removes it."
        self.st.setText("Status - " + text)
    def retire_old(self, d):
        """older versions used the manager's own loader for raw only: switch that off, so there is one permanent patch"""
        a = self.app(); s = getattr(a, "settings", None)
        if not s or not s.get("raw_dirs"): return
        try:
            from mm import stalk
            s["raw_dirs"] = [x for x in s["raw_dirs"] if stalk.norm(x) != stalk.norm(d)]; store.save_settings(s); stalk.sync(s)
        except Exception: pass
    def act(self, title, fn, working):
        """the work runs in a thread (patching takes a while); the window stays usable and reports when it is done"""
        from mm.app import info
        if self.busy: return
        d = self.gdir(); self.progress = ""
        if not d: return info(self.window(), title, "Game executable not found: set it in Settings first.")
        self.retire_old(d); result = []
        def work():
            try: loader_remove(d); result.append(fn(os.path.join(d, "mhfo.dll")))
            except PermissionError: result.append("Windows would not let the file be written. Close the game and try again.")
            except Exception as ex: result.append("Could not do it: %s" % ex)
        def check():
            if self.busy.is_alive():
                if self.progress: self.st.setText("Status - " + self.progress + "...")
                return
            self.timer.stop(); self.busy = None; self.bt_apply.setEnabled(True); self.bt_restore.setEnabled(True)
            info(self.window(), title, result[0] if result else "Could not do it."); self.refresh_status(); self.on_change and self.on_change()
        self.bt_apply.setEnabled(False); self.bt_restore.setEnabled(False); self.st.setText("Status - " + working)
        self.busy = threading.Thread(target=work, daemon=True); self.timer = QTimer(self); self.timer.timeout.connect(check); self.busy.start(); self.timer.start(200)
    def do_apply(self): self.act("Permanent patch", lambda dll: apply_patch(dll, self.here, lambda text: setattr(self, "progress", text)), "unpacking and patching your mhfo.dll, please wait...")
    def do_restore(self): self.act("Restore original", restore, "restoring...")

class Page(QWidget):
    def __init__(self, here, parent=None, compact=False):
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
        self.pp = PermPanel(here, self, on_change=self.wording); v.addWidget(self.pp)
        v.addStretch(); QTimer.singleShot(60, self.wording)
    def wording(self):
        if self.compact and getattr(self, "pp", None) is not None: self.pp.setVisible(False)
        self.patched = {"raw": True, "element_status": True} if self.pp.is_on() else {}
        for k, (t, a, b, title, desc) in self.roww.items():
            pt = bool(self.patched.get(k)); a.setText(BLOAT[k][0] if pt else title) if k in BLOAT else None; b.setText(BLOAT[k][1] if pt else desc) if k in BLOAT else None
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

def create_widget(mod_dir, version, parent=None, compact=False): return Page(mod_dir, parent, compact)
