# Iframe Viewer

For **Monster Hunter Frontier (Forward.5)**. Shows your hunter's timing on screen:

- **Iframe bar** (green): the invincibility frames left, with the starting duration next to it.
- **Hitstop bar** (white): the hitstop left.
- **Hit indicator** (red): lights up while a monster's attack overlaps your hunter, whether you are hit or would have been if you were not invincible.

Position, size and colour of each element are in **CONFIG**. Turn on **Edit mode** to see all of them while you place them.

## Install
1. Set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `IframeViewer_Forward5_v1.0.0.zip` and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**. Press **CONFIG** to change what is shown; saving applies it while the game runs.

## Notes
- **Early release:** tested against a Forward.5 memory dump in an emulator, not yet in a running game.
- The mod only reads the game's data and draws on top of the picture. It changes no game code or data, adds no files to the game folder and sends nothing to the server.
- It draws through Direct3D 8. After updating the mod to a newer version, restart the game.
- Forward.5 only.
- The hit indicator is worked out from the attack shapes and your hurtbox each frame, so it can differ slightly from the game on the frame a hit lands.
- Source code is in `src/` (C). To build, from inside `src/`:
  ```
  zig cc -target x86-windows-gnu -shared -O2 -s -mstackrealign -I . -o iframe_viewer_f5.dll iframe_viewer_f5.c
  ```
  Then zip `mod.json` and the DLL together.

## Credits
- **[Relial](https://github.com/Relial)**: author of the original [iframe-viewer](https://github.com/Relial/iframe-viewer) for ZZ (MIT licence, see `LICENSE`). This is a port of it.
- **WillTheHunter**: Forward.5 port.
- **Claude (Anthropic)**: AI assistance.

This is an **AI-assisted project**: WillTheHunter did the direction; Claude did the reverse engineering for the port and wrote the code and documentation.
