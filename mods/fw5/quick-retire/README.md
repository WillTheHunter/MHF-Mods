# Quick Retire

A quality of life mod for **Monster Hunter Frontier (Forward.5)**: **retire from a quest with one button**, **skip the wait after completing one**, and **send or sell all rewards** automatically.

Based on **[Relial's mhfz-quick-retire](https://github.com/Relial/mhfz-quick-retire)**.
Works with the **[MHF Mod Manager & Loader](https://github.com/WillTheHunter/MHF-Mod-Manager)**: install the manager first, then add this mod with **Add Mod**.

## Install
1. Install and set up the [Mod Manager](https://github.com/WillTheHunter/MHF-Mod-Manager) with a Forward.5 profile (version key `F5`).
2. Download `QuickRetire_Forward5_v1.0.0.zip` with the **Download mod** button on this page and press **Add Mod** in the manager (or drag the `.zip` into its window).
3. Switch the mod **ON** and press **CONFIG** to choose your buttons.

## Options
| Option | Default | What it does |
|---|---|---|
| Skip the wait (keyboard / controller) | Delete / none | After completing a quest, ends the countdown. You still collect your rewards yourself. |
| Always skip the wait | off | The same, without pressing anything. You get no time to carve. |
| On-screen hint and its position | on, top right | Shows your skip button while the countdown can be skipped. |
| Reward screen | Collect them myself | **Send all to item box** or **Sell all for zenny**, using the game's own menu actions. It acts about 1.5 seconds after the screen opens; **press any button or click before then to keep control**. Selling cannot be undone. |
| Retire from quest (keyboard / controller) | none | **Hold for 1 second** to retire, using the game's own retire function. |
| Skip the end screen timers after retiring | on | Speeds up the screens after you retire. |

## Online
Retiring goes through the game's own retire function, which also informs your party. The skips change only your own game's timers. **Online play has not been tested yet.**

## Notes
- The reward actions and skips have been tested in an emulator, not yet in the real game.
- Cutscenes (intro, monster finish, victory) are **not** skipped.
- Your `mhfo.dll` on disk is not modified.
- The hint may not show in exclusive fullscreen; use windowed or borderless.
- Source code is in `src/` (C, built from inside that folder with `zig cc -target x86-windows-gnu -shared -O2 -s -I. retire_f5.c -o retire_f5.dll -luser32 -lgdi32`). The compiled DLL is only in the release zip.
- Forward.5 only. If something fails, open the manager's **Settings > Logs** and attach `core.log` to an issue.

## Credits
- **WillTheHunter**: author of this Forward.5 version.
- **[Relial](https://github.com/Relial)**: the original quick retire plugin.
- **Claude (Anthropic)**: AI assistance.

This is an **AI-assisted project**: WillTheHunter directed it; Claude did the porting work for Forward.5 and wrote the code and documentation.

## License
MIT, see [LICENSE](LICENSE).
