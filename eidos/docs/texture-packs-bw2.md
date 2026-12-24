# HD texture packs (White 2 / Black 2)

eidos can draw the game's textures (characters, Pokémon, effects, the title)
from HD images in place of the DS ones, as the 3DS emulators do with texture
packs.  The pack is the player's own: it is made from their ROM's textures and
never ships with the app.

## Folders

On a phone, in the app's user folder (`Documents/eidos` when the app may write
there, else the app's own folder):

| Folder | What it holds |
|---|---|
| `textures/bw2-IRDO/` (White 2) or `textures/bw2-IREO/` (Black 2) | the pack: the HD images the game uses |
| `textures/bw2-IRDO-export/` | the textures the export wrote, to redraw |

## Making a pack

1. Open the LOG menu, turn on **EXPORTAR** (EXPORTAR: SIM) and play through the
   parts you want to redraw.  Each texture is written once, as
   `<width>x<height>_<name>.png`; the line shows how many were written.
2. Redraw an image at 2 to 8 times its size each way (the same times both
   ways: a 256x128 sheet becomes 1024x512 at 4x), keeping its layout: the
   game cuts its sprites out of these sheets piece by piece (head, body,
   arms), so each piece stays where it is.  Keep the transparency.
3. Put the redrawn image, under the same file name, in the pack folder.
4. **TEXTURAS HD** in the LOG menu switches the pack on and off (on by
   default) and shows how many of its images are in use.

## How a texture is found

- A cut-out (a texture with see-through texels: a sprite) goes by its
  outline, so one image covers every palette the game shows it in: the fade
  at a battle's start, a silhouette, a flash, a shiny.  The image is drawn as
  it is in the sprite's own colours; in a faded one it is recoloured to
  match what the game shows.
- Any other texture goes by its drawing (the order of its colours), so its
  fades share one image too.
- An image whose size is not 2 to 8 times the texture's is left out, and the
  log says so (`texpack: ...`).

Code: `engine/platform/texpack.c` (finding, recolouring, PNG files),
`engine/platform/plat_gl3d.c` (the upload), `engine/boot_bw2/main.c` (the
folders and the menu).
