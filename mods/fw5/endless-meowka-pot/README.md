# Endless Meowka Pot

A quality of life mod for **Monster Hunter Frontier (Forward.5)**: a rented **Lucky or Super Meowka Pot never runs out**, so your extra pots stay.

Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `EndlessMeowkaPot_Forward5_v1.0.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**.
4. Buy a **Super Meowka Pot** (or a Lucky one) in the game, once.

## How it works
- While the mod is on, collecting from the extra pots takes no use off your rental.
- You still need to own a rental: the mod does not give you one. The number of pots still depends on your stamp level (up to 6).
- Switching the mod off makes the rental count down again from where it was.

## Notes
- Your `mhfo.dll` on disk is not modified. Your save keeps the number of uses you have left.
- Source code is in `src/` (C, built from inside that folder with `zig cc -target x86-windows-gnu -shared -O2 -s -I. meowka_f5.c -o meowka_f5.dll`). The compiled DLL is only in the release zip.
- Forward.5 only. If something fails, open the manager's **Settings > Logs** and attach `core.log` to an issue.

## Credits
- **WillTheHunter**: author.
- **Claude (Anthropic)**: AI assistance.
- Built for the **[MHF Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager)**, which was inspired by [Relial](https://github.com/Relial)'s manager.

This is an **AI-assisted project**: WillTheHunter directed it; Claude wrote the code and documentation.
