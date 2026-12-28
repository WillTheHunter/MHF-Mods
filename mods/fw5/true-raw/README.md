# True Raw Display

A display mod for **Monster Hunter Frontier Forward.5** that shows the **true raw attack, true element and true status** values on the weapon screens, instead of the inflated numbers the game shows by default.
**It changes only what is drawn on screen.** It does not touch damage, your equipment, your save or anything the server sees.

Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) (add your game's `mhf.exe` to a profile whose version key is `F5` for Forward.5).
2. Download the package `TrueRaw_Forward5_v1.1.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON** and press **Launch**. Open the smithy or weapon screen: the numbers should be the real ones.
4. **CONFIG** has two switches: show true raw, show true element/status. Switching the mod off restores the game as it was.
5. **Optional - permanent true values (no manager running in background needed).**
   - **Forward.5:** the **Permanent patch** box writes everything into `mhfo.dll` only (backup kept; **Restore original** undoes it): the true raw table, plus a small routine so that element and status formats ending in `%3d0` / `%2d0` are printed without the final `0`. `mhfpac.bin` is no longer changed.

## How the Forward.5 element / status patch works
The formats come from the game's data files, but they are all printed by `sprintf` / `vsnprintf` inside `mhfo.dll`. The first instructions of both jump to a routine placed in unused space at the end of the code section. It hands them a copy of a format ending in `%3d0` / `%2d0` without the `0`; all other text passes unchanged.

## Notes
- Settings are kept on your own PC in the mod's folder, not on the server.
- Source code: `src/` (C, built with `zig cc -target x86-windows-gnu -shared -O2` against `mhf_core.h`) plus the settings page `ui.py`. Compiled DLLs are only in the release downloads.
- Several mods can run together and with a permanently patched DLL: a runtime patch whose bytes are already in place is simply accepted and left alone.

## Credits
- **Relial**: original True Raw mod ([github.com/Relial](https://github.com/Relial)); this is a port of that idea to Forward.5 and G5.2.
- **WillTheHunter**: porting, reverse engineering and testing.
- **Claude (Anthropic)**: AI assistance.

This is an **AI-assisted project**: it was built by WillTheHunter together with Claude (Anthropic's AI model). WillTheHunter did the reverse engineering, direction, testing and a good part of the work; Claude wrote much of the code and documentation. Everything was tested by hand in the real game.
