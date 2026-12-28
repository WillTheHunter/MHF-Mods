"use strict";
const app = document.getElementById("app");

// Small DOM helper: el("a", {href: "x", class: "y"}, "text", node)
function el(tag, attrs = {}, ...kids) {
  const n = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (v === null || v === undefined || v === false) continue;
    if (k.startsWith("on")) n.addEventListener(k.slice(2), v);
    else n.setAttribute(k, v === true ? "" : v);
  }
  n.append(...kids.filter(k => k !== null && k !== undefined && k !== false));
  return n;
}
const path = p => p.split("/").map(encodeURIComponent).join("/");
const size = b => b < 1024 ? b + " B" : b < 1048576 ? (b / 1024).toFixed(0) + " KB" : (b / 1048576).toFixed(1) + " MB";
const hue = c => ({ "party": "party", "quality of life": "qol", "display": "display" }[c.toLowerCase()] || "other");
const gem = c => el("span", { class: "gem gem-" + hue(c), "aria-hidden": "true" });
const modUrl = m => "mod.html?id=" + encodeURIComponent(m.game + "/" + m.id);
const stored = {
  get(k) { try { return localStorage.getItem(k); } catch { return null; } },
  set(k, v) { try { localStorage.setItem(k, v); } catch { /* private window */ } }
};

async function load() {
  const r = await fetch("data/catalog.json", { cache: "no-cache" });
  if (!r.ok) throw new Error("data/catalog.json: " + r.status);
  return r.json();
}

// "Report a problem" button; left out when site.json has no issues_url
const report = site => site.issues_url ? el("div", { class: "report" },
  el("a", { class: "btn ghost", href: site.issues_url }, "Report a problem"),
  el("span", {}, "Something broken? Tell me on GitHub.")) : null;

const newIcon = m => m.fresh ? el("img", { class: "new-icon", src: "assets/theme/new.png", alt: "New", width: "60", height: "19" }) : null;

// The top of the home page and of each game's list
const hero = site => el("header", { class: "hero" },
  el("h1", {}, site.heading || site.title),
  el("p", {}, site.intro),
  el("div", { class: "manager" },
    el("a", { class: "btn", href: site.manager.url }, site.manager.label),
    el("span", {}, site.manager.note)),
  report(site));

/* ---------- home: what was added or updated, and when ---------- */
function home(data) {
  const { site, mods } = data;
  const updates = data.updates || [];
  document.title = site.title;
  const day = iso => new Date(iso + "T12:00:00").toLocaleDateString("en-GB", { day: "numeric", month: "long", year: "numeric" });

  function row(item, latest) {
    const m = mods.find(x => x.game === item.game && x.id === item.id);
    const game = site.games.find(g => g.id === m.game).name;
    const what = item.kind === "new" ? "New mod" : "Updated";
    const rel = m.releases[0];
    return el("li", {},
      el("div", { class: "what" },
        el("a", { class: "name", href: modUrl(m) }, m.name), latest ? newIcon(m) : null,
        el("p", {}, m.summary)),
      el("div", { class: "get" },
        el("span", { class: "ver" }, [game, what, item.version && "version " + item.version].filter(Boolean).join(", ")),
        latest ? el("a", { class: "btn small", href: path(rel.url), download: rel.file, "aria-label": "Download " + m.name + " for " + game }, "Download") : null));
  }
  const section = (u, i) => el("section", { class: "update" },
    el("h2", {}, (i ? "" : "Latest update, ") + day(u.date)),
    el("ul", { class: "mods" }, ...u.items.map(item => row(item, i === 0))));

  app.replaceChildren(
    hero(site),
    ...(updates.length ? updates.map(section) : [el("p", { class: "note" }, "No releases have been added yet.")]));
}

/* ---------- catalogue ---------- */
function catalog(data) {
  const { site, mods } = data;
  document.title = site.title;
  const q = new URLSearchParams(location.search);
  let game = q.get("game") || stored.get("game");
  if (!site.games.some(g => g.id === game)) game = site.games[0].id;
  let cat = "";

  const tabs = el("div", { class: "games", role: "group", "aria-label": "Game" });
  const chips = el("div", { class: "chips", role: "group", "aria-label": "Category" });
  const list = el("div", { "aria-live": "polite" });

  function draw() {
    stored.set("game", game);
    history.replaceState(null, "", "?game=" + game);
    tabs.replaceChildren(...site.games.map(g => el("button", {
      type: "button", "aria-pressed": String(g.id === game),
      onclick: () => { game = g.id; cat = ""; draw(); tabs.querySelector('[aria-pressed="true"]').focus(); }
    }, g.name, el("small", {}, plural(mods.filter(m => m.game === g.id).length)))));

    const here = mods.filter(m => m.game === game);
    const cats = data.categories.filter(c => here.some(m => m.category === c));
    chips.replaceChildren(...["", ...cats].map(c => el("button", {
      type: "button", "aria-pressed": String(c === cat),
      onclick: () => { cat = c; draw(); chips.querySelector('[aria-pressed="true"]').focus(); }
    }, c ? gem(c) : null, c || "All")));

    const shown = cats.filter(c => !cat || c === cat);
    list.replaceChildren(...(shown.length ? shown.map(c => el("section", {},
      el("h2", {}, gem(c), c),
      el("ul", { class: "mods" }, ...here.filter(m => m.category === c).map(row))
    )) : [el("p", { class: "note" }, "No mods for this game yet.")]));
  }
  const plural = n => n === 1 ? "1 mod" : n + " mods";

  function row(m) {
    const rel = m.releases[0];
    return el("li", {},
      el("div", { class: "what" },
        el("a", { class: "name", href: modUrl(m) }, m.name), newIcon(m),
        el("p", {}, m.summary)),
      el("div", { class: "get" },
        m.version ? el("span", { class: "ver" }, "Version " + m.version) : null,
        rel ? el("a", { class: "btn small", href: path(rel.url), download: rel.file, "aria-label": "Download " + m.name }, "Download")
            : el("span", { class: "ver" }, "No release yet")));
  }

  app.replaceChildren(hero(site), tabs, chips, list);
  draw();
}

/* ---------- single mod ---------- */
function slugger() {
  const seen = {};
  return text => {
    const base = text.trim().toLowerCase().replace(/[^\p{L}\p{N}\s_-]/gu, "").replace(/\s/g, "-");
    const n = seen[base] = (seen[base] ?? -1) + 1;
    return n ? base + "-" + n : base;
  };
}

function renderReadme(box, md, m, mods) {
  box.innerHTML = DOMPurify.sanitize(marked.parse(md, { gfm: true }));
  const slug = slugger();
  box.querySelectorAll("h1,h2,h3,h4,h5,h6").forEach(h => { h.id = "r-" + slug(h.textContent); });
  const norm = u => u.toLowerCase().replace(/\/+$/, "").replace(/\.git$/, "");
  box.querySelectorAll("a[href]").forEach(a => {
    const href = a.getAttribute("href");
    if (href.startsWith("#")) { a.setAttribute("href", "#r-" + href.slice(1)); return; }
    // Links to a mod's old repository go to its page here instead.
    const same = mods.filter(x => x.replaces.some(u => norm(u) === norm(href)));
    const to = same.find(x => x.game === m.game) || same[0];
    if (to) a.setAttribute("href", modUrl(to));
    else if (!/^[a-z]+:/i.test(href)) a.setAttribute("href", path(m.base + href));
  });
  box.querySelectorAll("img[src]").forEach(i => {
    const src = i.getAttribute("src");
    if (!/^[a-z]+:/i.test(src)) i.src = path(m.base + src);
  });
  box.querySelectorAll("table").forEach(t => { const w = el("div", { class: "scroll" }); t.replaceWith(w); w.append(t); });
  box.querySelectorAll("pre code").forEach(c => hljs.highlightElement(c));
}

function sourceBrowser(m) {
  const view = el("div", { class: "viewer" });
  let asked = 0;
  async function open(f, button) {
    const turn = ++asked;
    tree.querySelectorAll("button").forEach(b => b.removeAttribute("aria-current"));
    button.setAttribute("aria-current", "true");
    const url = path(m.base + "src/" + f.path);
    const head = el("div", { class: "file-head" },
      el("strong", {}, f.path), el("span", {}, size(f.size)),
      el("a", { class: "btn small ghost", href: url, download: f.path.split("/").pop() }, "Download file"));
    if (!f.text || f.size > 500000) {
      view.replaceChildren(head, el("p", { class: "note" }, "This file can't be previewed. Download it to open it."));
      return;
    }
    view.replaceChildren(head, el("p", { class: "note" }, "Loading…"));
    let text;
    try {
      const r = await fetch(url, { cache: "no-cache" });
      if (!r.ok) throw new Error(r.status);
      text = (await r.text()).replace(/\r\n/g, "\n").replace(/\n$/, "");
    } catch {
      if (turn === asked) view.replaceChildren(head, el("p", { class: "note" }, "The file didn't load. Select it again to retry."));
      return;
    }
    if (turn !== asked) return;
    const lines = text.split("\n").length;
    const code = el("code", {}, text);
    const ext = f.path.split(".").pop().toLowerCase();
    const lang = { py: "python", pyw: "python", c: "c", h: "c", json: "json", ini: "ini", bat: "dos", md: "markdown" }[ext];
    if (lang && hljs.getLanguage(lang) && text.length < 200000) { code.className = "language-" + lang; hljs.highlightElement(code); }
    view.replaceChildren(head, el("div", { class: "code", tabindex: "0" },
      el("pre", { class: "nums", "aria-hidden": "true" }, Array.from({ length: lines }, (_, i) => i + 1).join("\n")),
      el("pre", {}, code)));
  }
  const tree = el("ul", { class: "tree" }, ...m.files.map(f => {
    const b = el("button", { type: "button", onclick: () => open(f, b) }, f.path);
    return el("li", {}, b);
  }));
  const first = tree.querySelector("button");
  if (first) first.click();
  return m.files.length ? el("div", { class: "source" }, tree, view)
    : el("p", { class: "note" }, "No source files have been added for this mod yet.");
}

async function modPage(data) {
  const { site, mods } = data;
  const id = new URLSearchParams(location.search).get("id");
  const m = mods.find(x => x.game + "/" + x.id === id);
  if (!m) {
    app.replaceChildren(el("p", { class: "note" }, "That mod isn't here. "), el("a", { href: "index.html" }, "See all mods"));
    return;
  }
  const game = site.games.find(g => g.id === m.game).name;
  document.title = m.name + " (" + game + ")";
  const rel = m.releases[0];

  const readme = el("article", { class: "readme", id: "panel-readme" });
  const source = el("section", { id: "panel-source", hidden: true });
  if (m.readme) {
    const r = await fetch(path(m.base + "README.md"), { cache: "no-cache" });
    if (r.ok) renderReadme(readme, await r.text(), m, mods);
    else readme.textContent = "The read me didn't load. Reload the page to retry.";
  } else readme.append(el("p", { class: "note" }, "This mod has no read me yet."));

  let built = false;
  const show = name => {
    readme.hidden = name !== "readme";
    source.hidden = name !== "source";
    bar.querySelectorAll("button").forEach(b => b.setAttribute("aria-pressed", String(b.dataset.tab === name)));
    if (name === "source" && !built) { built = true; source.append(sourceBrowser(m)); }
  };
  const tab = (name, label) => el("button", {
    type: "button", "data-tab": name,
    onclick: () => { history.replaceState(null, "", location.search + (name === "source" ? "#source" : "")); show(name); }
  }, label);
  const bar = el("div", { class: "tabs", role: "group", "aria-label": "View" },
    tab("readme", "Read me"), tab("source", "Source code"));

  const fact = (k, v) => v ? el("div", {}, el("dt", {}, k), el("dd", {}, v)) : null;
  // "A, B" / "A & B" / "A and B" / "A + B" / "A; B" -> more than one author
  const authorCount = a => String(a || "").split(/\s*(?:,|;|&|\+|\/|\band\b)\s*/i).filter(Boolean).length;
  app.replaceChildren(
    el("nav", {},
      el("a", { href: "index.html?game=" + m.game }, "All " + game + " mods"),
      el("a", { href: site.manager.url }, "Mod Manager")),
    el("header", { class: "mod-head" },
      el("h1", {}, m.name, newIcon(m)),
      el("p", {}, m.summary),
      el("dl", {}, fact("Game", game), fact("Category", el("span", {}, gem(m.category), m.category)),
        fact("Version", m.version), fact(authorCount(m.author) > 1 ? "Authors" : "Author", m.author)),
      m.note ? el("p", { class: "note" }, m.note) : null,
      el("div", { class: "actions" },
        rel ? el("a", { class: "btn", href: path(rel.url), download: rel.file }, "Download mod", el("small", {}, size(rel.size)))
            : el("span", { class: "btn off" }, "No release file yet"),
        m.source ? el("a", { class: "btn ghost", href: path(m.source.url), download: m.source.file },
            "Download source", el("small", {}, size(m.source.size))) : null),
      m.releases.length > 1 ? el("details", {}, el("summary", {}, "Other downloads"),
        el("ul", {}, ...m.releases.slice(1).map(x => el("li", {},
          el("a", { href: path(x.url), download: x.file }, x.file), " (" + size(x.size) + ")")))) : null),
    bar, readme, source,
    // replaceChildren() would print a null as the word "null", so the footer is only added when it exists
    ...(site.issues_url ? [el("footer", {}, report(site))] : []));

  const hash = decodeURIComponent(location.hash);
  show(hash === "#source" ? "source" : "readme");
  if (hash.startsWith("#r-")) document.getElementById(hash.slice(1))?.scrollIntoView();
}

// index.html is the home page; index.html?game=... lists that game's mods
const view = document.body.dataset.page === "mod" ? modPage : new URLSearchParams(location.search).has("game") ? catalog : home;
load().then(view).catch(err => {
  console.error(err);
  app.replaceChildren(el("p", { class: "note" },
    "The mod list didn't load. If you opened this file from your computer, run: python tools/build.py --serve"));
});
