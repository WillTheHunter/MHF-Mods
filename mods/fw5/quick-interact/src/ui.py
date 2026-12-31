"""Config page of the Quick Interact mod (runs inside the Mod Manager, themed).
   binds.txt and targets.txt in the mod folder are shared with the DLL; capture.req / fire.req are requests to it."""
import os, json
from PySide6.QtCore import Qt, QTimer
from PySide6.QtGui import QFont
from PySide6.QtWidgets import QWidget, QVBoxLayout, QHBoxLayout, QGridLayout, QLabel, QComboBox, QCheckBox, QLineEdit, QPushButton, QScrollArea
from mm.theme import Panel, pick_font, SANS

NBINDS = 16
T_NONE, T_NPC, T_OBJ, T_CAPTURED = 0, 1, 2, 3
TARGETS = [("Nothing", T_NONE, 0), ("Legendary Artisan (smithy)", T_NPC, 88), ("Smithy master", T_NPC, 85), ("Equipment box", T_OBJ, 0x35),
           ("Item box", T_OBJ, 0x26), ("Extra box", T_OBJ, 0x29), ("Quest departure", T_OBJ, 0x11)]
KEYS = [("None", 0)] + [("F%d" % i, 0x6F + i) for i in range(1, 13)] + [("Numpad %d" % i, 0x60 + i) for i in range(10)] \
     + [(c, ord(c)) for c in "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"] + [("Insert", 0x2D), ("Delete", 0x2E), ("Home", 0x24), ("End", 0x23), ("Page Up", 0x21), ("Page Down", 0x22)]
MODS = [("no modifier", 0), ("Shift +", 1), ("Alt +", 2)]
DEFAULTS = [(0x78, 0, 1, T_NPC, 88), (0x79, 0, 1, T_OBJ, 0x35), (0x7A, 0, 1, T_OBJ, 0x26)]   # F9 artisan, F10 equipment box, F11 item box
CORNERS = ["Top left", "Top right", "Bottom left", "Bottom right"]
LABEL = "background:transparent;color:#a9b9c6;"

H = "color:#e7c98b;font-size:15px;font-weight:700;letter-spacing:1px;background:transparent;"
OBJ_NAMES = {0x35: "Equipment box", 0x26: "Item box", 0x29: "Extra box", 0x11: "Quest departure"}

class Page(QWidget):
    def __init__(self, here, parent=None, compact=False):
        super().__init__(parent); self.here = here; self.compact = compact; self.stamp = {}
        try: self.state = json.load(open(self.path("gui_state.json"), encoding="utf-8"))
        except Exception: self.state = {}
        self.names = self.state.get("names", {})
        v = QVBoxLayout(self); v.setContentsMargins(0, 0, 0, 0); v.setSpacing(4 if compact else 10)
        info = QLabel("Press a bind's key in town to use its target from a distance. NPCs must be in your current area (the Legendary Artisan is in the smithy). "
                      "To put a new target on a bind: stand by it until its prompt shows, then press 'Capture current target' in that bind (or Ctrl + its key), and name it.")
        info.setWordWrap(True); info.setStyleSheet("color:#90a4b4;font-size:13px;"); v.addWidget(info); info.setVisible(not compact)
        self.artisan = QCheckBox("Legendary Artisan in town every day"); v.addWidget(self.artisan)
        self.bento = QCheckBox("Hunter Bento also with a quest accepted"); v.addWidget(self.bento)
        row = QWidget(); hw = QHBoxLayout(row); hw.setContentsMargins(0, 0, 0, 0)
        self.warn = QCheckBox("Yellow warning if a quest is accepted without a bento"); hw.addWidget(self.warn)
        self.corner = QComboBox(); self.corner.addItems(CORNERS); hw.addWidget(self.corner); hw.addStretch(); v.addWidget(row)
        self.daily = QCheckBox("Keep daily quests up to date"); v.addWidget(self.daily)
        self.status = QLabel(""); self.status.setWordWrap(True); self.status.setStyleSheet("color:#e7c98b;font-size:13px;"); v.addWidget(self.status)
        sc = QScrollArea(); sc.setWidgetResizable(True); sc.setMinimumHeight(340 if compact else 0); inner = QWidget()
        self.col = QVBoxLayout(inner); self.col.setSpacing(5 if compact else 12); self.col.setContentsMargins(0, 0, 8, 0); sc.setWidget(inner); v.addWidget(sc, 1); self.scroll = sc
        self.load()
        for c in (self.artisan, self.bento, self.warn, self.daily): c.toggled.connect(self.set_option)
        self.corner.currentIndexChanged.connect(self.set_option)
        self.timer = QTimer(self); self.timer.timeout.connect(self.refresh); self.timer.start(500); self.refresh()

    # ---- files
    def path(self, name): return os.path.join(self.here, name)
    def mtime(self, name):
        try: return os.stat(self.path(name)).st_mtime_ns
        except OSError: return None
    def read_lines(self, name):
        try: return open(self.path(name), errors="replace").read().splitlines()
        except OSError: return []
    def write(self, name, text):
        try: open(self.path(name), "w").write(text); self.stamp[name] = self.mtime(name); return True
        except Exception as e: self.status.setText("Could not write %s: %s" % (name, e)); return False
    def load(self):
        for n in ("binds.txt", "targets.txt"): self.stamp[n] = self.mtime(n)
        self.targets = []                                   # (id, description)
        for line in self.read_lines("targets.txt"):
            a = line.split()
            try:
                tid = int(a[0])
                if a[1] == "npc": desc = "NPC type %d" % int(a[2])
                else:
                    kind = int.from_bytes(bytes.fromhex(a[3])[2:4], "little")
                    desc = "%s, area %s" % (OBJ_NAMES.get(kind, "object type %d" % kind), a[2])
                self.targets.append((tid, desc))
            except (ValueError, IndexError): pass
        self.binds = {}; opts = {"artisan": True, "bento": True, "bentowarn": True, "daily": True}; corner = 1
        if self.mtime("binds.txt") is None: self.binds = {i: list(b) for i, b in enumerate(DEFAULTS)}
        for line in self.read_lines("binds.txt"):
            a = line.split()
            try:
                if a[0] in opts: opts[a[0]] = a[1] != "0"
                elif a[0] == "corner": corner = int(a[1]) & 3
                elif a[0] == "bind" and 0 <= int(a[1]) < NBINDS: self.binds[int(a[1])] = [int(x) for x in a[2:7]]    # vk mods auto type id
            except (ValueError, IndexError): pass
        self.corner.blockSignals(True); self.corner.setCurrentIndex(corner); self.corner.blockSignals(False)
        for c, k in ((self.artisan, "artisan"), (self.bento, "bento"), (self.warn, "bentowarn"), (self.daily, "daily")):
            c.blockSignals(True); c.setChecked(opts[k]); c.blockSignals(False)
        self.rebuild()
    def save_binds(self):
        out = ["artisan %d" % self.artisan.isChecked(), "bento %d" % self.bento.isChecked(),
               "bentowarn %d" % self.warn.isChecked(), "corner %d" % self.corner.currentIndex(), "daily %d" % self.daily.isChecked()]
        for i in sorted(self.binds):
            b = self.binds[i]
            if not b[0] and not b[3]: b = [0, 0, 1, 0, 0]       # an empty bind is still written so that it stays on the page
            out.append("bind %d %d %d %d %d %d" % ((i,) + tuple(b)))
        self.write("binds.txt", "\n".join(out) + "\n")
    def save_names(self):
        try: json.dump({"names": self.names}, open(self.path("gui_state.json"), "w", encoding="utf-8"))
        except Exception: pass

    # ---- actions
    def set_option(self, _): self.save_binds()
    def request(self, name, text):
        if self.write(name, text): self.status.setText("Request sent - the game must be running with this mod ON, and you must be in town.")
    def rename(self, tid, edit):
        t = edit.text().strip()
        if t == self.names.get(str(tid), ""): return
        self.names[str(tid)] = t; self.save_names(); QTimer.singleShot(0, self.rebuild)
    def delete_target(self, tid):
        self.write("targets.txt", "".join(l + "\n" for l in self.read_lines("targets.txt") if l.split()[:1] != [str(tid)]))
        self.names.pop(str(tid), None); self.save_names()
        for b in self.binds.values():
            if b[3] == T_CAPTURED and b[4] == tid: b[3], b[4] = T_NONE, 0
        self.save_binds(); self.load()
    def add_bind(self):
        free = [i for i in range(NBINDS) if i not in self.binds]
        if not free: self.status.setText("All %d binds are in use." % NBINDS); return
        self.binds[free[0]] = [0, 0, 1, 0, 0]; self.save_binds(); self.rebuild()
    def delete_bind(self, i): self.binds.pop(i, None); self.save_binds(); self.rebuild()
    def changed(self, i, target, mod, key, auto, choices):
        _, typ, ident = choices[target.currentIndex()]
        self.binds[i] = [KEYS[key.currentIndex()][1], MODS[mod.currentIndex()][1], int(auto.isChecked()), typ, ident]; self.save_binds()

    # ---- widgets
    def panel(self, title):
        pn = Panel(corners=False, radius=6); g = QVBoxLayout(pn); g.setContentsMargins(*((8, 5, 8, 6) if self.compact else (18, 12, 18, 14))); g.setSpacing(3 if self.compact else 8)
        t = QLabel(title); t.setFont(pick_font(SANS, 15, QFont.Bold, 1.0)); t.setStyleSheet(H); g.addWidget(t); return pn, g
    def label(self, text):
        l = QLabel(text); l.setStyleSheet(LABEL); return l
    def button(self, text, fn):
        b = QPushButton(text); b.clicked.connect(lambda _=False: fn()); return b
    def name_edit(self, tid, desc):
        e = QLineEdit(self.names.get(str(tid), "")); e.setPlaceholderText("type a name (%s)" % desc)
        e.setStyleSheet("QLineEdit{border:1px solid #6b7785;border-radius:4px;padding:3px 6px;}")
        e.editingFinished.connect(lambda tid=tid, e=e: self.rename(tid, e)); return e
    def target_name(self, tid, desc): return self.names.get(str(tid)) or desc
    def rebuild(self):
        pos = self.scroll.verticalScrollBar().value()
        while self.col.count():
            w = self.col.takeAt(0).widget()
            if w: w.hide(); w.deleteLater()
        pn, g = self.panel("SAVED TARGETS")
        if not self.targets: g.addWidget(self.label("The list is empty."))
        for tid, desc in self.targets:
            row = QWidget(); h = QGridLayout(row); h.setContentsMargins(0, 0, 0, 0)
            e = self.name_edit(tid, desc)
            h.addWidget(e, 0, 0); h.addWidget(self.button("Use now", lambda tid=tid: self.request("fire.req", "t %d" % tid)), 0, 1)
            h.addWidget(self.button("Delete", lambda tid=tid: self.delete_target(tid)), 0, 2); h.addWidget(self.label(desc), 1, 0); h.setColumnStretch(0, 1); g.addWidget(row)
        saved = pn
        choices = TARGETS + [("Saved: " + self.target_name(t, d), T_CAPTURED, t) for t, d in self.targets]
        for i in sorted(self.binds): self.col.addWidget(self.bind_panel(i, choices))
        self.col.addWidget(self.button("Add bind", self.add_bind)); self.col.addWidget(saved); self.col.addStretch()
        QTimer.singleShot(0, lambda: self.scroll.verticalScrollBar().setValue(pos))
    def bind_panel(self, i, choices):
        vk, mods, auto_, typ, ident = self.binds[i]
        pn, v = self.panel("BIND %d" % (i + 1)); body = QWidget(); g = QGridLayout(body); g.setContentsMargins(0, 0, 0, 0); g.setColumnStretch(1, 1); v.addWidget(body)
        target = QComboBox(); target.addItems([c[0] for c in choices])
        target.setCurrentIndex(next((n for n, c in enumerate(choices) if c[1] == typ and (typ == T_NONE or c[2] == ident)), 0))
        g.addWidget(self.label("Target"), 0, 0); g.addWidget(target, 0, 1)
        desc = dict(self.targets).get(ident) if typ == T_CAPTURED else None
        if desc: name = self.name_edit(ident, desc)
        else:
            name = QLineEdit(); name.setEnabled(False); name.setPlaceholderText("capture a target to name it")
        g.addWidget(self.label("Name"), 1, 0); g.addWidget(name, 1, 1)
        keys = QWidget(); h = QHBoxLayout(keys); h.setContentsMargins(0, 0, 0, 0)
        mod = QComboBox(); mod.addItems([m[0] for m in MODS]); mod.setCurrentIndex(next((n for n, m in enumerate(MODS) if m[1] == mods), 0)); h.addWidget(mod)
        key = QComboBox(); key.setMaxVisibleItems(18); key.addItems([k[0] for k in KEYS]); key.setCurrentIndex(next((n for n, k in enumerate(KEYS) if k[1] == vk), 0)); h.addWidget(key, 1)
        g.addWidget(self.label("Key"), 2, 0); g.addWidget(keys, 2, 1)
        auto = QCheckBox("Interact automatically"); auto.setChecked(bool(auto_)); g.addWidget(auto, 3, 1)
        btns = QWidget(); h2 = QHBoxLayout(btns); h2.setContentsMargins(0, 0, 0, 0)
        h2.addWidget(self.button("Capture current target", lambda i=i: self.request("capture.req", "c %d" % i)))
        h2.addWidget(self.button("Use now", lambda i=i: self.request("fire.req", "b %d" % i)))
        h2.addWidget(self.button("Remove bind", lambda i=i: self.delete_bind(i))); h2.addStretch(); g.addWidget(btns, 4, 0, 1, 2)
        fn = lambda *_, a=(i, target, mod, key, auto, choices): self.changed(*a)
        for c in (target, mod, key): c.currentIndexChanged.connect(fn)
        auto.toggled.connect(fn)
        return pn
    def refresh(self):
        if any(self.mtime(n) != self.stamp.get(n) for n in ("binds.txt", "targets.txt")): self.load()     # the game saved something
        m = self.mtime("status.txt")
        if m is not None and m != self.stamp.get("status.txt"):
            self.stamp["status.txt"] = m; self.status.setText("Game: " + " ".join(self.read_lines("status.txt")))

def create_widget(mod_dir, version, parent=None, compact=False): return Page(mod_dir, parent, compact)
