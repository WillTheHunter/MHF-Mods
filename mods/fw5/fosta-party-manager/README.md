# Fosta Party Manager

A party mod for **Monster Hunter Frontier (Forward.5)**: take **three rastas** into the quest, choose **who** they are, **which weapon** and **which armor** each one wears, and give them **custom names**.
It is applied on your own client when a quest starts; **the custom names are visual only** (shown on your screen, not stored on the server) and nothing is written to your save.

Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `FostaPartyManager_Forward5_v1.0.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**, press **CONFIG**, and for each of the three slots choose the rasta source (game default / normal rasta), the weapon and the armor, plus an optional visual name.
4. Start a quest: the choices are read at quest start. Switching the mod off restores the game as it was.

## Notes
- The mod stores its choices in its own folder next to the manager (`mods/<game>/fosta_party_manager/`), on your PC only.
- Source code is in `src/` (C, built with `zig cc -target x86-windows-gnu -shared -O2` against `mhf_core.h`, plus the CONFIG page `ui.py` and the normal-rasta list). The compiled DLL is only in the release zip.
- Forward.5 only for now.

## Credits
- **WillTheHunter**: author.
- **Claude (Anthropic)**: AI assistance.
- Built for the **[MHF Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager)**, which was inspired by [Relial](https://github.com/Relial)'s manager.

This is an **AI-assisted project**: it was built by WillTheHunter together with Claude (Anthropic's AI model). WillTheHunter did the reverse engineering, direction, testing and a good part of the work; Claude wrote much of the code and documentation. Everything was tested by hand in the real game.
