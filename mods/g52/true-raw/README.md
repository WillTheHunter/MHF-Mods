# True Raw Display

A display mod for **Monster Hunter Frontier G5.2** that shows the **true raw attack, true element and true status** values on the weapon screens, instead of the inflated numbers the game shows by default.
**It changes only what is drawn on screen.** It does not touch damage, your equipment, your save or anything the server sees.

Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) (add your game's `mhf.exe` to a profile whose version key is `G5` for G5.2).
2. Download the package `TrueRaw_G5.2_v1.1.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON** and press **Launch**. Open the smithy or weapon screen: the numbers should be the real ones.
4. **CONFIG** has two switches: show true raw, show true element/status. Switching the mod off restores the game as it was.
5. **Optional - permanent true values (no manager running in background needed).**
   - **G5.2:** **Apply permanent patch** renames the packed `mhfo.dll` to `mhfo.dll.mhfmm.bak` (the file is not rewritten, so it keeps its date), then builds a new `mhfo.dll` from it: unpacked, with true raw, element and status in it. **Restore original** renames your file back. It only acts on the exact G5.2 file it was made from (SHA-256 `8ead2e3c...a37e1`). If your game loads `mhfo-hd.dll`, that file is not covered.

## How the G5.2 patch works
The game's `mhfo.dll` is packed. **No game file and no extra program is shipped with the mod**: `src/patcher.py`, plain Python using only the standard library, builds the patched DLL from your own file. It decrypts each packed section (RC4, key = MD5 of the section's 8-byte header), decompresses it (LZ77 with Huffman coded symbols), undoes the CALL / JMP address filter, writes the import table back and applies the changes (12 places that read the raw multiplier table, the two text functions and two format strings). The result is checked against a known SHA-256 before anything on disk is changed.

To package the mod: put `mod.json`, `ui.py`, `patcher.py` and the compiled `true_raw_g5.dll` at the root of the zip.

## Notes
- Settings are kept on your own PC in the mod's folder, not on the server.
- Source code: `src/` (C, built with `zig cc -target x86-windows-gnu -shared -O2` against `mhf_core.h`) plus the settings page `ui.py`. Compiled DLLs are only in the release downloads.
- Several mods can run together and with a permanently patched DLL: a runtime patch whose bytes are already in place is simply accepted and left alone.
- If a number still looks wrong on G5.2, open the manager's **Settings > Logs** and report the problem with `core.log` attached.

## Credits
- **Relial**: original True Raw mod ([github.com/Relial](https://github.com/Relial)); this is a port of that idea to Forward.5 and G5.2.
- **WillTheHunter**: porting, reverse engineering and testing.
- **Claude (Anthropic)**: AI assistance.

This is an **AI-assisted project**: it was built by WillTheHunter together with Claude (Anthropic's AI model). WillTheHunter did the reverse engineering, direction, testing and a good part of the work; Claude wrote much of the code and documentation. Everything was tested by hand in the real game.
