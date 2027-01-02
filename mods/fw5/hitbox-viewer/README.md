# Hitbox Viewer

For **Monster Hunter Frontier (Forward.5)**. Draws the game's collision shapes in 3D during a quest:

| Shape | Default | Colour |
|---|---|---|
| Monster hitboxes (attacks) | on | yellow |
| Hunter hitboxes (attacks), yours and other hunters' | on | red |
| Hunter hurtboxes | off | green |
| Monster hurtboxes, one colour per part or per hit zone | off | mixed |
| Hurtbox numbers (when one attack overlaps several, the lower number usually wins) | off | |

**Shape style** can be **Solid** (translucent) or **Wireframe** (see-through line cages). Each one can be switched in **CONFIG**, together with colours, opacity and drawing through walls.

## Install
1. Set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `HitboxViewer_Forward5_v1.1.0.zip` and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON**. Press **CONFIG** to change what is shown; saving applies it while the game runs.

## Notes
- **Early release:** tested against a Forward.5 memory dump in an emulator, not yet in a running game.
- The mod only reads the game's data and draws on top of the picture. It changes no game code or data, adds no files to the game folder and sends nothing to the server.
- It draws through Direct3D 8. After updating the mod to a newer version, restart the game.
- Forward.5 only.
- With **Draw through walls and models** off, shapes are depth tested against what the game left in its depth buffer. This is the least certain option; leave it on if shapes go missing.
- Source code is in `src/` (C). To build, from inside `src/`:
  ```
  zig cc -target x86-windows-gnu -shared -O2 -s -mstackrealign -I . -o hitbox_viewer_f5.dll hitbox_viewer_f5.c
  ```
  Then zip `mod.json` and the DLL together.

## Credits
- **[Relial](https://github.com/Relial)**: author of the original [hitbox-viewer](https://github.com/Relial/hitbox-viewer) for ZZ (MIT licence, see `LICENSE`). This is a port of it.
- **WillTheHunter**: Forward.5 port.
- **Claude (Anthropic)**: AI assistance.

This is an **AI-assisted project**: WillTheHunter did the direction; Claude did the reverse engineering for the port and wrote the code and documentation.
