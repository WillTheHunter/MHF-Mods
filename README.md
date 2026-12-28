# MHF Mods

The website for my Monster Hunter Frontier mods: every mod's read me, source code and release downloads in one repository.

## Publish it (once)
1. Create a **public** repository on GitHub, for example `MHF-Mods`.
2. Upload everything in this folder to it (GitHub Desktop is easiest; see below for the web page).
3. In the repository open **Settings > Pages** and set **Source** to **GitHub Actions**.
4. Open the **Actions** tab, pick **Publish website** and press **Run workflow**. Every later change publishes by itself.

The site appears at `https://willthehunter.github.io/MHF-Mods/` (the last part is your repository's name).

## Where your files go

| Mod | Release file goes in | Source goes in |
|---|---|---|
| Rasta Party Manager | `mods/fw5/rasta-party-manager/release/` | `mods/fw5/rasta-party-manager/src/` |
| Fosta Party Manager | `mods/fw5/fosta-party-manager/release/` | `mods/fw5/fosta-party-manager/src/` |
| Hold to Gather | `mods/fw5/hold-to-gather/release/` | `mods/fw5/hold-to-gather/src/` |
| Quick Interact | `mods/fw5/quick-interact/release/` | `mods/fw5/quick-interact/src/` |
| Box Swap | `mods/fw5/box-swap/release/` | `mods/fw5/box-swap/src/` |
| True Raw (Forward.5) | `mods/fw5/true-raw/release/` | `mods/fw5/true-raw/src/` |
| True Raw (G5.2) | `mods/g52/true-raw/release/` | `mods/g52/true-raw/src/` |
| HP and Size Overlay | `mods/fw5/hp-size-overlay/release/` | `mods/fw5/hp-size-overlay/src/` |

`src/` is already filled with a copy of each public repository as of 28 December 2026. Replace a file only if you have a newer one.

* Release files can be `.zip`, `.7z`, `.rar`, `.exe` or `.pyw`. Keep the version in the name (`..._v1.1.0.zip`): the page shows it, and the highest version becomes the main download. Older ones are listed under "Other downloads".
* You don't make source zips. The site builds them from `src/`, the read me and the licence.
* The `PUT_RELEASE_ZIP_HERE.txt` files only keep the empty folders. You can delete each one after adding its release.

## Add a mod
Create `mods/<game>/<mod-name>/` with `README.md`, `src/` and `release/`. Name, description and category are read from the `mod.json` in your release zip. To set them yourself, add an `info.json`:

```json
{ "name": "My Mod", "summary": "One sentence.", "category": "Display", "author": "WillTheHunter" }
```

A new category appears by itself. To add a game, add it to `games` in `site.json` and create `mods/<its id>/`.

## Change the site
* `site.json`: title, introduction, Mod Manager link, games, category order. Put your repository's issues address in `issues_url` to show a "Report a problem" link.
* `assets/style.css`: colours and fonts.
* Preview on your PC: `python tools/build.py --serve`, then open http://localhost:8000.

## Uploading from the GitHub web page
The web page takes at most 100 files at a time and 25 MB per file, so upload the folders in a few goes. Make sure `.github/workflows/pages.yml` arrived; if it didn't, use **Add file > Create new file**, type that path as the name and paste the file's content.

## Your old repositories
Keep them until the new site works. Then, rather than deleting them, replace each read me with a link to its new page and **archive** the repository, so old links keep working. The Mod Manager's read me lists some of the old addresses; update that table too.
