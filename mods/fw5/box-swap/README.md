# Box Swap

A quality of life mod for **Monster Hunter Frontier (Forward.5)**: in town, using the **item box opens the equipment box**.

A Forward.5 port of **[Relial's box-swap](https://github.com/Relial/box-swap)**, itself a port of [Pax's](https://github.com/Paxlord) Box Swap plugin.
Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `BoxSwap_Forward5_v1.0.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**. Press **CONFIG** to choose whether it also swaps after you have accepted a quest.

## How it works
- By default the swap happens only while **no quest is accepted**, so the item box works as usual when you prepare for a hunt.
- Choose **Always** on the CONFIG page to swap with a quest accepted too. Switch the mod off and on again in the manager after changing this.
- Switching the mod off restores the game as it was.

## Notes
- Only your own client is changed at run time: your `mhfo.dll` on disk and your save are not modified. The mod keeps its settings in its own folder next to the manager (`mods/<game>/box_swap_f5/`).
- Source code is in `src/` (C, built from inside that folder with `zig cc -target x86-windows-gnu -shared -O2 -I. box_f5.c -o box_f5.dll -luser32`, plus the CONFIG page `ui.py`). The compiled DLL is only in the release zip.
- Forward.5 only. If something fails, open the manager's **Settings > Logs** and attach `core.log` to an issue.

## Credits
- **WillTheHunter**: author of this Forward.5 version.
- **[Pax](https://github.com/Paxlord)**: the original Box Swap plugin.
- **[Relial](https://github.com/Relial)**: the [box-swap](https://github.com/Relial/box-swap) port this one is based on.
- **Claude (Anthropic)**: AI assistance.
- Built for the **[MHF Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager)**, which was inspired by [Relial](https://github.com/Relial)'s manager.

This is an **AI-assisted project**: WillTheHunter directed and tested it in game; Claude did the porting work for Forward.5 and wrote the code and documentation.

## License
MIT, see [LICENSE](LICENSE). The original plugin is MIT licensed, Copyright (c) 2026 Relial.
