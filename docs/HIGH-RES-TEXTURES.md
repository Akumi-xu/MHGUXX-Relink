# High-resolution textures

MHGUXX-Relink can dump the game's textures and load upscaled PNG replacements for them. The runtime support is
ported from MHXXRecomp's `texpack.c`; the extraction and upscaling tools are under `tools/`.

## Settings

In `mhguxx-relink.ini` (or F1 > Graphics):

```ini
[Graphics]
TextureDump = Off
TexturePack = Auto
```

- `TextureDump = On` saves every 2D texture the game uploads, the first time it is uploaded, to
  `textures/dump/<key>.png` (plus `textures/dump/index.txt`). The dump is for making a pack; turn it off afterwards.
- `TexturePack` loads pictures from `textures/load/` by the same `<key>.png` names:
  - `Off`: no pack.
  - `Gear`: replaces equipment pictures (the `textures/load` folders other than `monsters/`).
  - `All`: also replaces monsters.
  - `Auto`: chooses from the graphics card's memory (`Off`, `Gear` or `All`).
- A pack picture may be any size with the same aspect ratio as the game's texture (for example 2x or 4x). A texture
  the game rewrites later goes back to its own picture. Both settings take effect after a restart.

## Making a pack

Two ways to get the game's textures as PNGs with matching keys:

1. Run the game with `TextureDump = On` and play through the areas whose textures you want; the game writes
   `textures/dump/`.
2. Extract textures from your own game files without playing:

   ```bash
   make texextract
   build/mhguxx-texextract <romfs folder> textures/extracted [<mod romfs folder> ...]
   ```

   On Windows the tool is `build/mhguxx-texextract.exe` (the same target builds it).

`textures/extracted/index.txt` lists each texture's key, size, kind (`color`, `mask`, `normal`), source `.arc` and
name, so you can choose groups.

Then upscale the colour pictures and resize masks/normal maps smoothly:

```bash
python tools/texpack/upscale.py textures/extracted textures/load --groups player,weapon,otomo --scale 4
# monsters are usually made at 2x:
python tools/texpack/upscale.py textures/extracted textures/load --groups enemy --scale 2
```

The upscaler needs Pillow (`pip install pillow`) and Real-ESRGAN's `realesrgan-ncnn-vulkan` with the
`realesrgan-x4plus-anime` model. On Windows the tool downloads the official Real-ESRGAN release the first time; on
other systems put the binary and its `models` folder in `tools/texpack/realesrgan/`. Real-ESRGAN is not bundled with
this repository and keeps its own license.

Copy the resulting `textures/load/` folder into the game's working folder (beside `log.txt`), set `TexturePack` to
`Gear`, `All` or `Auto`, and restart. Already-upgraded pictures in the destination are skipped, so a run can be
stopped and resumed.
