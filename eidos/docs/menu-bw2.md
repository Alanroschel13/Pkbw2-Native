# The game's menu on Android (White 2)

The menu button (☰) opens the app's own menu, built as Galar X6 Native
builds its menu: one panel that slides in from the right over the dimmed
game, with tabs down its left side. Each setting is a card that shows its
choices as chips and explains the chosen one, and a status line at the
bottom replaces pop-ups.

Where the button is:

- In the one-screen layout (the eidos interface), at the top right corner.
- In the stacked and side-by-side layouts, in the controller.

## Tabs

| Tab | What is there |
|---|---|
| Início | Continue playing, Save log and screen, Make an error report, the current state |
| Tela | The screens' layout (one / stacked / side by side), the full controller in the one-screen layout |
| Saves | Write the save to its file now, a dated backup copy (`backups/`) |
| Depuração | The error report, save log and screen, continuous recording, the log's folder |
| Sobre | The app's version, the game's build |

## How it talks to the game

- **Opening it.** `engine/boot_bw2/main.c` writes `w2-debug/estado.txt`,
  then sets the `EIDOS_OPEN_MENU` hint. `host/sdl.c` turns that hint into
  `SDL_SendAndroidMessage(0x8001)`, and `EidosActivity.onUnhandledMessage`
  then opens `GameMenu` on the UI thread. Without `EIDOS_BW2_NATIVE_MENU`
  (desktop builds), the button opens the drawn LOG menu as before.
- **The choices.** They reach the game as keys F1 to F12, through
  `SDLActivity.onNativeKeyDown`, and `bw2_menu_key` handles them:

  | Key | Command |
  |---|---|
  | F1 | Log and screenshot |
  | F2 / F3 | Continuous recording on / off |
  | F4 / F5 / F6 | One screen / stacked / side by side |
  | F7 / F8 | Texture export on / off |
  | F9 / F10 | HD textures on / off |
  | F11 | Full controller |
  | F12 | Flush the save to its file |

- **What carries over to the next start.** The choices are kept in the
  `eidos` preferences, and `EidosActivity.getArguments` turns them into
  environment variables: `EIDOS_BW2_LAYOUT` and `EIDOS_BW2_PADS`.
- **No "HD" look.** The smoothed sprites and the texture pack are off
  (`EIDOS_SPRITE_SMOOTH=0`, `EIDOS_TEXPACK=0`, set by `main.c` unless a run
  sets them): the game's own pictures as they are. F7 to F10 still work for
  tests.

## The error report

`DebugReport.java` builds one ZIP in `Download/eidos`, the way X6's
`DebugBundle` does, and then opens Android's share sheet. The ZIP holds:

- The phone, its chip, Android, memory, storage and the screen.
- The menu's choices.
- The game's log for this session and the one before.
- `estado.txt`, plus `stderr.txt` and `stderr.last.txt`.
- The newest screenshots, up to 24 MB.
- Why Android ended the app's last runs, with the traces of the newest native
  crashes and "not responding" errors.
- `logcat`.

It never includes anything from the game's files or the save.
