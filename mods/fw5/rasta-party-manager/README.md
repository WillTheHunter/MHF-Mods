# Rasta Party Manager

A party mod for **Monster Hunter Frontier (Forward.5)**: take **three rastas** into the quest, including the **legendary rastas**, choose **who** they are, **which weapon** each one wields (legendary rastas keep their fixed armor; normal rastas also get a chosen armor) and give them **custom names**.
It is applied on your own client when a quest starts; **the custom names are visual only** (shown on your screen, not stored on the server) and nothing is written to your save.

The version without the legendary rastas is **[Fosta Party Manager](https://github.com/WillTheHunter/MHF-Fosta-Party-Manager)**.
Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `RastaPartyManager_Forward5_v1.0.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**, press **CONFIG**, and for each of the three slots choose the rasta source (game default / legendary rasta / normal rasta), the weapon (and armor for normal rastas), plus an optional visual name.
4. Start a quest: the choices are read at quest start. Switching the mod off restores the game as it was.

## Notes
- Only your own client is changed: nothing is sent to or stored on the server, and nothing is written to your save. The mod keeps its choices in its own folder next to the manager (`mods/<game>/rasta_party_full/`).
- It plays well with the other mods and with a permanently patched `mhfo.dll`: a runtime patch whose bytes are already in place is accepted and left alone.
- Source code is in `src/` (C, built with `zig cc -target x86-windows-gnu -shared -O2` against `mhf_core.h`, plus the CONFIG page `ui.py` and the rasta data). The compiled DLL is only in the release zip.
- Forward.5 only for now. If something fails, open the manager's **Settings > Logs** and attach `core.log` to an issue.

## Credits
- **WillTheHunter**: author.
- **Claude (Anthropic)**: AI assistance.
- Built for the **[MHF Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager)**, which was inspired by [Relial](https://github.com/Relial)'s manager.

This is an **AI-assisted project**: it was built by WillTheHunter together with Claude (Anthropic's AI model). WillTheHunter did the reverse engineering, direction, testing and a good part of the work; Claude wrote much of the code and documentation. Everything was tested by hand in the real game.
