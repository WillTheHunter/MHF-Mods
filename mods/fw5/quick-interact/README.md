# Quick Interact

A quality of life mod for **Monster Hunter Frontier (Forward.5)**: press a key to **talk to a town NPC or use an object from a distance**, keep the **Legendary Artisan in town every day** get **Hunter Bento even after accepting a quest** and stop **daily quests going missing**.

A Forward.5 port of **[Relial's quick-interact](https://github.com/Relial/quick-interact)**.
Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `QuickInteract_Forward5_v1.2.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON** and press **CONFIG** to set up your keys.

## Features
- Up to 16 key binds, each with an optional Shift or Alt modifier.
- Default keys: **F9** Legendary Artisan, **F10** equipment box, **F11** item box.
- **Capture current target** in a bind (or Ctrl + the bind's key) saves the NPC or object whose prompt is showing. Saved targets can be named and deleted.
- **Legendary Artisan every day**: if you are already in the smithy when you switch it on, leave and re-enter.
- **Hunter Bento with a quest accepted**: the option is no longer greyed out, and a bento cooked after accepting is given to you at quest start.
- **Party bento**: if you posted the quest and eat afterwards, the quest is uploaded to the server again with your meal. Hunters who join after that get it without any mod; hunters already in the quest get it if they also have this mod.
- **Daily quests**: the game reads your daily quest count only at log in and never keeps more than one, so after using it the next one stays hidden until you relog. The mod asks the server again every few seconds while you are in town.
- **No-bento warning**: yellow text in a corner of the game window while a quest is accepted and you have no bento. Optional, pick the corner on the CONFIG page.

## Limits
- NPC binds work only while the NPC is in your current area (the Legendary Artisan is in the smithy).
- Hunters who were already in the quest when the host ate need this mod to receive the meal, and need to be in town for a few seconds before departing.
- Daily quests: you still hold one at a time (that is the game's limit); the next appears after you use it. Reopen the quest counter if it was already open.
- The warning may not show over exclusive fullscreen.
- The server has the last word: it may refuse things the client now offers.
- The original plugin's automatic quest re-take is not ported.

## Notes
- Besides changing your own client at run time, the mod sends the server two ordinary game messages (the quest block and the daily count request). Your `mhfo.dll` on disk and your save file are not modified. The mod keeps its settings in its own folder next to the manager (`mods/<game>/quick_interact_f5/`).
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
