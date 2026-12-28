"""Config page of the Fosta Party Manager mod (runs inside the Mod Manager, themed).  Writes control files into the mod folder:
   legend_slotN.bin / normal_slotN.txt (N = 0..2) and custom_nameN.txt (N = 1..3).  The DLL reads them at the next quest start."""
import os, json
from PySide6.QtCore import Qt
from PySide6.QtGui import QFont
from PySide6.QtWidgets import QWidget, QVBoxLayout, QHBoxLayout, QGridLayout, QLabel, QComboBox, QLineEdit, QScrollArea
from mm.theme import Panel, Btn, pick_font, SANS, SERIF, col

TYPE_NAME = {6: "blademaster", 7: "gunner"}
LEGEND_ORDER = ["Flora", "Guinelle", "Natasha", "Tiala", "Uwel", "Frau", "Taizo", "Lea", "Keith", "Circa", "Edward"]
SRC_RANDOM, SRC_LEGEND, SRC_NORMAL = "Random rasta (game default)", "Legendary rasta", "Normal rasta"

def _load(here, name, default):
    try: return json.load(open(os.path.join(here, name), encoding="utf-8"))
    except Exception: return default

class Page(QWidget):
    def __init__(self, here, parent=None, compact=False):
        super().__init__(parent); self.here = here; self.compact = compact
        self.NORMAL = _load(here, "normal_rastas.json", {"rastas": []})["rastas"]; self.LEGEND = _load(here, "legendary_data.json", {})
        self.LEGENDS = [n for n in LEGEND_ORDER if n in self.LEGEND]; self.SOURCES = [SRC_RANDOM] + ([SRC_LEGEND] if self.LEGEND else []) + [SRC_NORMAL]
        self.state = _load(here, "gui_state.json", {}); self.w = {}; self._wc = {}; self._ac = {}; self._busy = False
        v = QVBoxLayout(self); v.setContentsMargins(0, 0, 0, 0); v.setSpacing(4 if compact else 10)
        info = QLabel("Slot 1 is your own contracted rasta. Choices are applied at the next quest start. Item settings (flutes, powders, knives) follow your own rasta. "
                      + ("Legendary rastas have fixed armor; only their weapon can be chosen." if self.LEGEND else "")); info.setWordWrap(True); info.setStyleSheet("color:#90a4b4;font-size:13px;"); v.addWidget(info); info.setVisible(not compact)
        sc = QScrollArea(); sc.setWidgetResizable(True); sc.setMinimumHeight(340 if compact else 0); inner = QWidget(); iv = QVBoxLayout(inner); iv.setSpacing(5 if compact else 12); iv.setContentsMargins(0, 0, 8, 0)
        for n in (0, 1, 2): iv.addWidget(self.build_slot(n))
        iv.addStretch(); sc.setWidget(inner); v.addWidget(sc, 1)
        for n in (0, 1, 2): self.restore(n)
    def build_slot(self, n):
        pn = Panel(corners=False, radius=6); g = QGridLayout(pn); g.setContentsMargins(*((8, 5, 8, 6) if self.compact else (18, 12, 18, 14))); g.setHorizontalSpacing(8 if self.compact else 12); g.setVerticalSpacing(3 if self.compact else 8); g.setColumnStretch(1, 1)
        t = QLabel("SLOT %d%s" % (n + 1, "  (your own rasta)" if n == 0 else "")); t.setFont(pick_font(SANS, 15, QFont.Bold, 1.0)); t.setStyleSheet("color:#e7c98b;font-size:15px;font-weight:700;letter-spacing:1px;background:transparent;"); g.addWidget(t, 0, 0, 1, 2)
        d = {"rows": {}}
        for r, (k, label) in enumerate((("src", "Type"), ("rasta", "Rasta"), ("weapon", "Weapon"), ("armor", "Armor set")), start=1):
            l = QLabel(label); l.setStyleSheet("background:transparent;color:#a9b9c6;"); c = QComboBox(); c.setMaxVisibleItems(18); d[k] = c; d["rows"][k] = (l, c); g.addWidget(l, r, 0); g.addWidget(c, r, 1)
        d["src"].addItems(self.SOURCES)
        l = QLabel("Custom name"); l.setStyleSheet("background:transparent;color:#a9b9c6;"); e = QLineEdit(); e.setMaxLength(11); e.setPlaceholderText("visual only, max 11 letters/digits - empty = original name"); d["name"] = e; e.setPlaceholderText("custom name (visual only)") if self.compact else None; g.addWidget(l, 5, 0); g.addWidget(e, 5, 1)
        d["src"].currentIndexChanged.connect(lambda _, n=n: self.on_src(n)); d["rasta"].currentIndexChanged.connect(lambda _, n=n: self.on_rasta(n))
        d["weapon"].currentIndexChanged.connect(lambda _, n=n: self.on_weapon(n)); d["armor"].currentIndexChanged.connect(lambda _, n=n: self.apply(n)); e.textChanged.connect(lambda _, n=n: self.set_name(n))
        self.w[n] = d; return pn
    # ---- data helpers
    def weapon_choices(self, r):
        seen, out = {}, []
        for w in self.NORMAL[r]["weapons"]:
            k = (w["type"], w["id"])
            if k in seen: continue
            seen[k] = 1; out.append(("%s | %s | HR %d+ | %s" % (TYPE_NAME[w["type"]], w["class"], w["hr_min"], w["name"]), w["row"], w["type"], w["hr_min"]))
        return out
    def armor_choices(self, r, typ):
        seen, out = {}, []
        for a in self.NORMAL[r]["armors"]:
            if a["type"] != typ: continue
            k = tuple(a["ids"])
            if k in seen: continue
            seen[k] = 1; out.append(("HR %d+ | %s" % (a["hr_min"], " / ".join(a["names"])), a["row"], a["hr_min"]))
        return out
    def paths(self, n): return os.path.join(self.here, "legend_slot%d.bin" % n), os.path.join(self.here, "normal_slot%d.txt" % n)
    def clear(self, n):
        for p in self.paths(n):
            if os.path.exists(p): os.remove(p)
    def show_rows(self, n, rasta, armor):
        d = self.w[n]
        for k, vis in (("rasta", rasta), ("weapon", rasta), ("armor", armor)): [x.setVisible(vis) for x in d["rows"][k]]
    def fill(self, c, items): c.blockSignals(True); c.clear(); c.addItems(items); c.blockSignals(False)
    # ---- events
    def on_src(self, n):
        if self._busy: return
        d = self.w[n]; s = d["src"].currentText()
        if s == SRC_RANDOM: self.show_rows(n, False, False); self.clear(n); self.save_state(n); return
        if s == SRC_LEGEND: self.show_rows(n, True, False); self.fill(d["rasta"], self.LEGENDS)
        else: self.show_rows(n, True, True); self.fill(d["rasta"], ["%d - %s" % (x["index"], x["name"]) for x in self.NORMAL])
        d["rasta"].setCurrentIndex(0); self.on_rasta(n)
    def on_rasta(self, n):
        if self._busy: return
        d = self.w[n]; i = d["rasta"].currentIndex()
        if i < 0: return
        if d["src"].currentText() == SRC_LEGEND:
            self.fill(d["weapon"], ["%s  [%s]" % (w["weapon"], w["element"] or "-") for w in self.LEGEND[self.LEGENDS[i]]]); d["weapon"].setCurrentIndex(0); self.apply(n)
        else:
            self._wc[n] = self.weapon_choices(i); self.fill(d["weapon"], [x[0] for x in self._wc[n]]); d["weapon"].setCurrentIndex(0); self.on_weapon(n)
    def on_weapon(self, n):
        if self._busy: return
        d = self.w[n]
        if d["src"].currentText() == SRC_NORMAL and d["weapon"].currentIndex() >= 0:
            r = d["rasta"].currentIndex(); w = self._wc[n][d["weapon"].currentIndex()]; self._ac[n] = self.armor_choices(r, w[2])
            self.fill(d["armor"], [x[0] for x in self._ac[n]]); best = 0
            for i, x in enumerate(self._ac[n]):
                if x[2] <= w[3]: best = i
            d["armor"].setCurrentIndex(best)
        self.apply(n)
    def apply(self, n):
        if self._busy: return
        d = self.w[n]; s = d["src"].currentText(); p, nf = self.paths(n); self.clear(n)
        try:
            if s == SRC_LEGEND and d["weapon"].currentIndex() >= 0:
                open(p, "wb").write(bytes.fromhex(self.LEGEND[self.LEGENDS[d["rasta"].currentIndex()]][d["weapon"].currentIndex()]["record"]))
            elif s == SRC_NORMAL and d["armor"].currentIndex() >= 0:
                r = d["rasta"].currentIndex(); w = self._wc[n][d["weapon"].currentIndex()]; a = self._ac[n][d["armor"].currentIndex()]
                open(nf, "w").write("%d %d %d" % (r, w[1], a[1]))
        except Exception: pass
        self.save_state(n)
    def set_name(self, n):
        v = self.w[n]["name"].text(); t = "".join(ch for ch in v if ch.isascii() and ch.isprintable())[:11]
        if t != v: self.w[n]["name"].setText(t); return
        p = os.path.join(self.here, "custom_name%d.txt" % (n + 1))
        try:
            if t: open(p, "w").write(t)
            elif os.path.exists(p): os.remove(p)
        except Exception: pass
        if not self._busy: self.state["name%d" % n] = t; self.dump()
    def dump(self):
        try: json.dump(self.state, open(os.path.join(self.here, "gui_state.json"), "w"))
        except Exception: pass
    def save_state(self, n):
        d = self.w[n]; self.state[str(n)] = {k: d[k].currentIndex() for k in ("src", "rasta", "weapon", "armor")}; self.dump()
    def restore(self, n):
        self._busy = True
        try:
            d = self.w[n]; st = self.state.get(str(n)); d["name"].setText(self.state.get("name%d" % n, ""))
            if not st: d["src"].setCurrentIndex(0); self.show_rows(n, False, False); return
            d["src"].setCurrentIndex(max(0, st["src"])); s = d["src"].currentText()
            if s == SRC_RANDOM: self.show_rows(n, False, False); return
            if s == SRC_LEGEND: self.show_rows(n, True, False); self.fill(d["rasta"], self.LEGENDS)
            else: self.show_rows(n, True, True); self.fill(d["rasta"], ["%d - %s" % (x["index"], x["name"]) for x in self.NORMAL])
            d["rasta"].setCurrentIndex(st["rasta"])
            if s == SRC_LEGEND: self.fill(d["weapon"], ["%s  [%s]" % (w["weapon"], w["element"] or "-") for w in self.LEGEND[self.LEGENDS[st["rasta"]]]]); d["weapon"].setCurrentIndex(st["weapon"])
            else:
                self._wc[n] = self.weapon_choices(st["rasta"]); self.fill(d["weapon"], [x[0] for x in self._wc[n]]); d["weapon"].setCurrentIndex(st["weapon"])
                w = self._wc[n][st["weapon"]]; self._ac[n] = self.armor_choices(st["rasta"], w[2]); self.fill(d["armor"], [x[0] for x in self._ac[n]]); d["armor"].setCurrentIndex(max(0, st["armor"]))
        except Exception: self.w[n]["src"].setCurrentIndex(0); self.show_rows(n, False, False)
        finally:
            self._busy = False
        self.apply(n)

def create_widget(mod_dir, version, parent=None, compact=False): return Page(mod_dir, parent, compact)
