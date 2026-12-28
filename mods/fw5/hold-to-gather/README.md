# Hold to Gather

A quality of life mod for **Monster Hunter Frontier (Forward.5)**: **keep the button held** and your hunter keeps **gathering, mining, catching bugs and carving** until the spot or the monster is used up. No more pressing the same button over and over.
Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## What it does
- **Action button (circle):** gathers, mines, catches bugs and carves. The pickaxe or bug net is picked the same way as with a normal press.
- **Item button:** holding it at a gathering spot keeps using your selected item, such as a pickaxe or bug net.
- You can hold the button while waiting for a carcass to drop: carving starts as soon as the icon appears next to the hunter.
- One press at a time: it waits for the animation to end before pressing again, instead of spamming the button.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `HoldToGather_Forward5_v1.0.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**. Press **CONFIG** if you only want one of the two buttons.
4. In a quest, hold the button next to a gathering spot, mining point, bug point or carcass.

## Notes
- Only your own client is affected: the mod presses buttons for you and the game does everything else with its normal checks. It writes nothing to your save and stores nothing on the server.
- Forward.5 only for now. If something fails, open the manager's **Settings > Logs** and attach `core.log` to an issue. The mod records its presses there (up to 300 lines per game session).
- Source code is in `src/` (C). The compiled DLL is only in the release zip. To build it, from inside `src/`:
  ```
  zig cc -target x86-windows-gnu -shared -O2 -s -I . -o hold_to_gather_f5.dll gather_f5.c
  ```
  Then zip `mod.json` and `hold_to_gather_f5.dll` together.

## Credits
- **WillTheHunter**: author.
- **Claude (Anthropic)**: AI assistance.
- Built for the **[MHF Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager)**, which was inspired by [Relial](https://github.com/Relial)'s manager.

This is an **AI-assisted project**: it was built by WillTheHunter together with Claude (Anthropic's AI model). WillTheHunter did the direction and testing in the real game; Claude did the reverse engineering for this mod and wrote the code and documentation.
