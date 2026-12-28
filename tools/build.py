#!/usr/bin/env python3
"""Builds the website into _site/.

    python tools/build.py           build
    python tools/build.py --serve   build, then preview on http://localhost:8000

Each mod is a folder mods/<game>/<mod-id>/ with:
    info.json    optional: name, summary, category, author, note, replaces
    README.md    shown on the mod's page
    LICENSE      optional
    src/         source files (browsable, and zipped for "Download source")
    release/     the download files (.zip, .7z, .rar, .exe, .pyw)
Anything info.json leaves out is read from mod.json (inside the release zip, or in src/).
"""
import functools, http.server, json, re, shutil, subprocess, sys, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "_site"
RELEASES = {".zip", ".7z", ".rar", ".exe", ".pyw"}
SKIP_DIRS = {"__pycache__", ".git"}


def read_json(path):
    try:
        return json.loads(path.read_text(encoding="utf-8-sig"))
    except FileNotFoundError:
        return {}
    except ValueError as e:
        sys.exit(f"{path.relative_to(ROOT)} is not valid JSON: {e}")


def mod_json_in(release):
    if release.suffix.lower() != ".zip":
        return {}
    try:
        with zipfile.ZipFile(release) as z:
            names = sorted((n for n in z.namelist() if n.split("/")[-1] == "mod.json"), key=len)
            return json.loads(z.read(names[0]).decode("utf-8-sig")) if names else {}
    except (zipfile.BadZipFile, ValueError) as e:
        sys.exit(f"{release.relative_to(ROOT)} could not be read: {e}")


def marked_version(stem):
    """The version a release file name marks with a "v": TrueRaw_G5.2_v1.1.0 -> 1.1.0 (not the game version 5.2)."""
    found = re.findall(r"(?<![A-Za-z0-9])v(\d+(?:\.\d+)+)", stem, re.I)
    return found[-1] if found else ""


def file_version(stem):
    """Marked version if there is one, otherwise the last dotted number in the name (or "")."""
    found = re.findall(r"(?<![\d.])(\d+(?:\.\d+)+)(?![\d.])", stem)
    return marked_version(stem) or (found[-1] if found else "")


def version_key(p):
    v = file_version(p.stem)
    return tuple(int(x) for x in v.split(".")) if v else ()


def is_text(data):
    if b"\0" in data:
        return False
    try:
        data.decode("utf-8")
        return True
    except UnicodeDecodeError:
        return False


def build_mod(game, folder):
    base = f"mods/{game}/{folder.name}/"
    info = read_json(folder / "info.json")
    src = folder / "src"
    files = sorted((p for p in src.rglob("*") if p.is_file() and not p.name.startswith(".")
                    and not SKIP_DIRS & set(p.relative_to(src).parts)),
                   key=lambda p: (len(p.relative_to(src).parts), p.relative_to(src).as_posix().lower())) if src.is_dir() else []
    releases = sorted((p for p in (folder / "release").glob("*") if p.is_file() and p.suffix.lower() in RELEASES),
                      key=lambda p: (version_key(p), p.suffix.lower() == ".zip", p.name), reverse=True)
    packaged = mod_json_in(releases[0]) if releases else {}
    meta = packaged or read_json(src / "mod.json")
    stem = releases[0].stem if releases else ""

    target = OUT / base
    target.mkdir(parents=True)
    extras = [folder / n for n in ("README.md", "LICENSE") if (folder / n).is_file()]
    for p in extras + files + releases:
        dest = target / p.relative_to(folder)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, dest)

    source = None
    if files:
        name = f"{folder.name}_{game}_source.zip"
        out = OUT / "downloads" / name
        out.parent.mkdir(exist_ok=True)
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
            for p in extras + files:
                z.write(p, f"{folder.name}/{p.relative_to(folder).as_posix()}")
        source = {"file": name, "url": f"downloads/{name}", "size": out.stat().st_size}

    category = info.get("category") or (meta.get("categories") or ["Other"])[0]
    return {
        "game": game, "id": folder.name, "base": base,
        "name": info.get("name") or meta.get("name") or folder.name,
        "summary": info.get("summary") or meta.get("description") or "",
        "category": category,
        "author": info.get("author") or meta.get("author") or "",
        # a "v1.2.3" in the file name wins; then mod.json; a bare dotted number in the name is the last resort
        "version": marked_version(stem) or meta.get("version") or info.get("version") or file_version(stem),
        "note": info.get("note", ""),
        "replaces": info.get("replaces", []),
        "readme": (folder / "README.md").is_file(),
        "files": [{"path": p.relative_to(src).as_posix(), "size": p.stat().st_size,
                   "text": is_text(p.read_bytes())} for p in files],
        "releases": [{"file": p.name, "url": base + "release/" + p.name, "size": p.stat().st_size} for p in releases],
        "source": source,
    }


def git(*args):
    """Output of a git command in the repository, or None if this folder isn't a git checkout."""
    try:
        return subprocess.run(["git", "-C", str(ROOT), "-c", "core.quotepath=false", *args],
                              capture_output=True, text=True, encoding="utf-8", check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return None


def update_history(mods):
    """What changed on which day, newest first, worked out from the commits that added release files.

    A mod is "new" on the first day it has a release and "updated" on every later day a release
    file is added or replaced. Editing source code or a read me doesn't count.
    """
    if (git("rev-parse", "--is-shallow-repository") or "").strip() == "true":
        sys.exit("The update dates need the full git history. "
                 "In .github/workflows/pages.yml, give actions/checkout 'fetch-depth: 0'.")
    log = git("log", "--reverse", "-M", "--name-status", "--format=@%cs", "--", "mods") or ""
    days, date = {}, ""
    for line in log.splitlines():
        if line.startswith("@"):
            date = line[1:]
            continue
        parts = line.split("\t")
        # skip blank lines, deletions and files that were only moved (same content)
        if len(parts) < 2 or parts[0] in ("D", "R100"):
            continue
        path = parts[-1].split("/")
        if len(path) != 5 or path[3] != "release" or Path(path[4]).suffix.lower() not in RELEASES:
            continue
        days.setdefault(date, {})[(path[1], path[2])] = marked_version(Path(path[4]).stem)

    current = {(m["game"], m["id"]): m for m in mods if m["releases"]}
    seen, updates = set(), []
    for date in sorted(days):
        items = []
        for key, version in days[date].items():
            if key in current:
                items.append({"game": key[0], "id": key[1], "kind": "updated" if key in seen else "new",
                              "version": version or current[key]["version"]})
            seen.add(key)
        if items:
            items.sort(key=lambda i: (i["kind"] != "new", current[(i["game"], i["id"])]["name"].lower()))
            updates.append({"date": date, "items": items})
    updates.reverse()
    # the "new" icon stays on everything in the latest update until the next one
    latest = {(i["game"], i["id"]) for i in updates[0]["items"]} if updates else set()
    for m in mods:
        m["fresh"] = (m["game"], m["id"]) in latest
    return updates


def build():
    site = read_json(ROOT / "site.json")
    shutil.rmtree(OUT, ignore_errors=True)
    OUT.mkdir()
    for name in ("index.html", "mod.html"):
        shutil.copy2(ROOT / name, OUT / name)
    shutil.copytree(ROOT / "assets", OUT / "assets")

    categories = list(site["categories"])
    mods = []
    for game in (g["id"] for g in site["games"]):
        for folder in sorted((ROOT / "mods" / game).glob("*")):
            if not folder.is_dir():
                continue
            mod = build_mod(game, folder)
            # "Quality of Life" and "Quality of life" are the same category
            match = next((c for c in categories if c.lower() == mod["category"].lower()), None)
            if match:
                mod["category"] = match
            else:
                categories.append(mod["category"])
            mods.append(mod)
    mods.sort(key=lambda m: m["name"].lower())

    updates = update_history(mods)
    (OUT / "data").mkdir()
    (OUT / "data" / "catalog.json").write_text(
        json.dumps({"site": site, "categories": categories, "mods": mods, "updates": updates}, indent=1), encoding="utf-8")
    for m in mods:
        print(f"  {m['game']}/{m['id']}: {len(m['files'])} source files, "
              f"{'release ' + m['releases'][0]['file'] if m['releases'] else 'NO RELEASE FILE'}")
    print(f"Built {len(mods)} mods into {OUT}")


if __name__ == "__main__":
    build()
    if "--serve" in sys.argv:
        handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(OUT))
        print("Preview: http://localhost:8000  (Ctrl+C to stop)")
        http.server.ThreadingHTTPServer(("127.0.0.1", 8000), handler).serve_forever()
