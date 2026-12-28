"""Config page of the Box Swap mod.  The one option lives in the [mod] section of config.txt, which the DLL reads when it loads."""
import os, configparser
from PySide6.QtGui import QFont
from PySide6.QtWidgets import QWidget, QVBoxLayout, QLabel, QComboBox
from mm.theme import Panel, pick_font, SANS

class Page(QWidget):
    def __init__(self, here, parent=None, compact=False):
        super().__init__(parent); self.path = os.path.join(here, "config.txt")
        v = QVBoxLayout(self); v.setContentsMargins(0, 0, 0, 0); v.setSpacing(4 if compact else 10)
        info = QLabel("In town, using the item box opens the equipment box instead."); info.setWordWrap(True); info.setStyleSheet("color:#90a4b4;font-size:13px;"); v.addWidget(info)
        pn = Panel(corners=False, radius=6); g = QVBoxLayout(pn); g.setContentsMargins(*((8, 5, 8, 6) if compact else (18, 12, 18, 14)))
        t = QLabel("ITEM BOX SWAP"); t.setFont(pick_font(SANS, 15, QFont.Bold, 1.0)); t.setStyleSheet("color:#e7c98b;font-size:15px;font-weight:700;letter-spacing:1px;background:transparent;"); g.addWidget(t)
        self.c = QComboBox(); self.c.addItems(["Only when no quest is accepted (original)", "Always, also with a quest accepted"]); g.addWidget(self.c)
        v.addWidget(pn); v.addStretch()
        try: self.c.setCurrentIndex(1 if self.read().getint("mod", "with_quest", fallback=0) else 0)
        except Exception: pass
        self.c.currentIndexChanged.connect(self.save)
    def read(self):
        cp = configparser.ConfigParser(interpolation=None, delimiters=("=",)); cp.optionxform = str; cp.read(self.path, encoding="utf-8"); return cp
    def save(self, i):
        try:
            cp = self.read()
            if not cp.has_section("mod"): cp.add_section("mod")
            cp.set("mod", "with_quest", str(i))
            with open(self.path, "w", encoding="utf-8") as f: cp.write(f, space_around_delimiters=False)
        except Exception: pass

def create_widget(mod_dir, version, parent=None, compact=False): return Page(mod_dir, parent, compact)
