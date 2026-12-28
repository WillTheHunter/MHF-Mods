# Quick Interact

A quality of life mod for **Monster Hunter Frontier (Forward.5)**: press a key to **talk to a town NPC or use an object from a distance**, keep the **Legendary Artisan in town every day** and get **Hunter Bento even after accepting a quest**.

A Forward.5 port of **[Relial's quick-interact](https://github.com/Relial/quick-interact)**.
Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `QuickInteract_Forward5_v1.1.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON** and press **CONFIG** to set up your keys.

## Features
- Up to 16 key binds, each with an optional Shift or Alt modifier.
- Default keys: **F9** Legendary Artisan, **F10** equipment box, **F11** item box.
- **Capture current target** in a bind (or Ctrl + the bind's key) saves the NPC or object whose prompt is showing. Saved targets can be named and deleted.
- **Legendary Artisan every day**: if you are already in the smithy when you switch it on, leave and re-enter.
- **Hunter Bento with a quest accepted**: the option is no longer greyed out, and a bento cooked after accepting is given to you at quest start.
- **No-bento warning**: yellow text in a corner of the game window while a quest is accepted and you have no bento. Optional, pick the corner on the CONFIG page.

## Limits
- NPC binds work only while the NPC is in your current area (the Legendary Artisan is in the smithy).
- A bento cooked after accepting is added on your own client only; other hunters in the quest may not receive it.
- The warning only knows about your own bento, not one packed by another quest host. It may not show over exclusive fullscreen.
- The server has the last word: it may refuse things the client now offers.
- The original plugin's automatic quest re-take is not ported.

## Notes
- Only your own client is changed at run time: your `mhfo.dll` on disk and your save are not modified. The mod keeps its settings in its own folder next to the manager (`mods/<game>/quick_interact_f5/`).
- Source code is in `src/` (C, built from inside that folder with `zig cc -target x86-windows-gnu -shared -O2 -I. quick_f5.c -o quick_f5.dll -luser32 -lgdi32`, plus the CONFIG page `ui.py`). The compiled DLL is only in the release zip.
- Forward.5 only. If something fails, open the manager's **Settings > Logs** and attach `core.log` to an issue.

## Credits
- **WillTheHunter**: author of this Forward.5 version.
- **[Relial](https://github.com/Relial)**: the original [quick-interact](https://github.com/Relial/quick-interact) plugin.
- **Claude (Anthropic)**: AI assistance.
- Built for the **[MHF Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager)**, which was inspired by [Relial](https://github.com/Relial)'s manager.

This is an **AI-assisted project**: WillTheHunter directed and tested it in game; Claude did the porting work for Forward.5 and wrote the code and documentation.

## License
MIT, see [LICENSE](LICENSE). The original plugin is MIT licensed, Copyright (c) 2026 Relial.
