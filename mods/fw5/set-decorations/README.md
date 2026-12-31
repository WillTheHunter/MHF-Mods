# Set Decorations

A quality of life mod for **Monster Hunter Frontier (Forward.5)**. In Forward.5 an equipment set only remembers the pieces. With this mod it also remembers the **decorations** in your weapon and armor, and your **Poogie cuffs**, like in later games.
Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## What it does
- **Register or overwrite a set:** the decorations in its pieces and your equipped cuffs are remembered.
- **Load a set:** what is fitted now goes back to the item box, and the remembered decorations and cuffs are taken from the box and fitted.
- **Browse your sets:** the skills shown for a set are the ones you will get when you load it. Looking at a set changes nothing.
- **Separate saves:** remembered sets are kept per server, so characters on different servers never mix.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `SetDecorations_Forward5_v1.0.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**.
4. **Register your sets again.** Sets saved before the mod have no remembered decorations.

## Options (CONFIG)
- **Change decorations when a set is loaded:** turn off for a test mode. Loading then only writes to `log.txt` what would change, and the set menu shows the game's normal skills.
- **Also remember and restore Poogie cuffs:** all three cuff pairs are remembered.

## Good to know
- Jewels and cuffs are taken from the **item box**, not the pouch. If one is missing, its slot stays empty and `log.txt` says which item ID.
- If the unlocked item box has no room for what comes out, nothing is changed.
- A piece in a set that is not the one you registered is left alone.

## Your data
The remembered sets are stored on your PC, next to the mod's folder, so updating the mod keeps them:

```
mods\<game>\set_decorations_data\sets_<server address>.txt
```

If a server's address changes, rename its file to the new name (`log.txt` in the mod's folder shows which file is used). Two characters on the **same** server share one file.
Nothing is added to the game folder and no extra data is sent to the server. The changed equipment and item box are saved by the game as usual, as if you had swapped everything by hand.

## Notes
- Forward.5 only for now. If something fails, attach the mod's `log.txt` and the manager's `core.log` to an issue.
- Source code is in `src/` (C). The compiled DLL is only in the release zip. To build it, from inside `src/`:
  ```
  i686-w64-mingw32-gcc -O2 -Wall -shared -static-libgcc -o setdeco_f5.dll setdeco_f5.c -liphlpapi
  ```
  Then zip `mod.json` and `setdeco_f5.dll` together.

## Credits
- **WillTheHunter**: author.
- **Claude (Anthropic)**: AI assistance.
- Built for the **[MHF Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager)**, which was inspired by [Relial](https://github.com/Relial)'s manager.

This is an **AI-assisted project**: it was built by WillTheHunter together with Claude (Anthropic's AI model). WillTheHunter did the direction and testing in the real game; Claude did the reverse engineering for this mod and wrote the code and documentation.
